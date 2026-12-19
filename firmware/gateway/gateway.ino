// GATEWAY: recibe el JSON del nodo por ESP-NOW (el nodo lo manda a la MAC de esta placa), lo muestra en el panel web,
// maneja LED y piezo, y habla con Telegram. Todo lo lento (Wi-Fi, HTTPS) va en una tarea del núcleo 0;
// el núcleo 1 (loop) solo atiende salidas y panel, y nunca espera a la red.
#include <WiFi.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <esp_now.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "secrets.h"
#include "config.h"
#include "web_index.h"

// Pines (ver docs/esquema.md)
const int LED_VERDE = 25, LED_AMARILLO = 26, LED_ROJO = 27, ALARMA = 23;   // ALARMA: piezo directo al pin y a GND
const bool PIEZO_PASIVO = true;   // true: piezo que necesita tono (lo normal en un disco suelto); false: zumbador activo (suena con solo 3 V)
const int TONO_HZ = 2500;
const int BOTON_INTERNET = 33;   // pulsador opcional entre este pin y GND: apaga/enciende el internet (el panel solo muestra el estado)
const unsigned long TELEGRAM_CADA_MS = 2000;
const unsigned long DATO_VIEJO_MS = 5000;    // sin paquetes durante este tiempo = nodo sin señal

struct Red { const char* ssid; const char* pass; };
const Red REDES[] = REDES_WIFI;
WiFiMulti wifiMulti;

QueueHandle_t ultimoDato;                    // largo 1 con overwrite: siempre el JSON más reciente
volatile unsigned long ultimoMs = 0;
volatile unsigned long paquetes = 0;         // cuenta de paquetes: el loop los reenvía al panel (no se toca el WebSocket desde el callback)
volatile bool internetActivo = true;         // false: el gateway suelta el Wi-Fi de internet (el panel, LED y alarma siguen)
volatile bool avisos = false;                // lecturas cada 2 s: apagadas por defecto; /sigue las activa. Los avisos por cambio de estado siempre salen

AsyncWebServer servidor(80);
AsyncWebSocket ws("/ws");

void alRecibir(const esp_now_recv_info_t*, const uint8_t* datos, int largo) {
  char buf[200];
  if (largo <= 0 || largo >= (int)sizeof buf) return;
  memcpy(buf, datos, largo); buf[largo] = 0;
  xQueueOverwrite(ultimoDato, buf);
  ultimoMs = millis();
  paquetes++;
}

bool datoFresco(char* buf) { return ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS && xQueuePeek(ultimoDato, buf, 0); }

// Lectura a mano del JSON del nodo (formato fijo). shortcut: para el LLM se usará ArduinoJson.
String resumen(const char* j) {
  float nivel = 0, vel = 0, eta = 0, dist = -1; char estado[12] = "?";
  sscanf(j, "{\"nodo\":%*d,\"nivel_cm\":%f,\"velocidad_cm_min\":%f,\"eta_min\":%f,\"estado\":\"%11[^\"]", &nivel, &vel, &eta, estado);
  const char* d = strstr(j, "\"distancia_cm\":"); if (d) dist = atof(d + 15);
  const char* ll = strstr(j, "\"lluvia_pct\":");
  String s = (ll ? "Lluvia: " + String(atoi(ll + 13)) + "% | " : String("")) + "Distancia: " + String(dist, 1) + " cm | nivel " + String(nivel, 1) + " cm | sube " + String(vel, 1) + " cm/min | ";
  s += eta < 0 ? "no sube" : "faltan " + String(eta, 1) + " min";
  return s + " | " + estado;
}

// ---- Telegram (solo se usa desde la tarea del núcleo 0) ----
WiFiClientSecure cli;
HTTPClient http;
String api(const char* metodo) { return String("https://api.telegram.org/bot") + TELEGRAM_TOKEN + "/" + metodo; }

int postJson(const char* metodo, const String& cuerpo) {
  if (!http.begin(cli, api(metodo))) return -1;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(cuerpo);
  if (code != 200) cli.stop();
  http.end();
  return code;
}

int enviar(const String& texto, const String& chat = TELEGRAM_CHAT_ID) {
  JsonDocument d; d["chat_id"] = chat; d["text"] = texto;   // ArduinoJson escapa comillas y saltos de línea
  String cuerpo; serializeJson(d, cuerpo);
  int code = postJson("sendMessage", cuerpo);
  Serial.printf("Telegram %d: %s\n", code, texto.c_str());
  return code;
}

String enlacePanel() { return "http://" + WiFi.localIP().toString(); }

String estadoDeJson(const char* j) {
  const char* p = strstr(j, "\"estado\":\"");
  if (!p) return "";
  p += 10;
  const char* f = strchr(p, '"');
  return f ? String(p).substring(0, f - p) : "";
}

// Mensaje fijo con los mismos datos: se usa si el LLM falla o tarda (el aviso debe salir siempre).
String plantilla(const char* j) {
  float nivel = 0, vel = 0;
  sscanf(j, "{\"nodo\":%*d,\"nivel_cm\":%f,\"velocidad_cm_min\":%f", &nivel, &vel);
  String e = estadoDeJson(j), n = String(nivel, 0) + " cm";
  const char* ll = strstr(j, "\"lluvia_pct\":");
  if (ll && atoi(ll + 13) >= 30) n += ", está lloviendo";
  if (e == "rojo") return "🔴 PELIGRO. Nivel alto del río (" + n + "). Alejarse del río y subir a zona alta ahora.";
  if (e == "amarillo") return "🟡 ATENCIÓN. El río está subiendo (" + n + ", " + String(vel, 1) + " cm/min). Prepárense para evacuar.";
  return "🟢 Río tranquilo (" + n + "). Sin peligro por ahora.";
}

// Pide a Groq el aviso en español sencillo. Devuelve "" si algo falla (el llamador usa la plantilla).
String preguntarLLM(const char* j, const char* modelo, const char* razonamiento) {
  if (!strlen(LLM_API_KEY)) return "";
  JsonDocument req;
  req["model"] = modelo; req["max_tokens"] = 300;
  if (*razonamiento) req["reasoning_effort"] = razonamiento;
  JsonArray m = req["messages"].to<JsonArray>();
  JsonObject sis = m.add<JsonObject>(); sis["role"] = "system";
  sis["content"] = "Eres un sistema de alerta de crecidas de ríos para una comunidad rural de Ecuador. Recibes una lectura en JSON: "
    "nivel_cm, velocidad_cm_min, eta_min (minutos para el nivel crítico; -1 si el agua no sube), estado (verde, amarillo o rojo) "
    "y lluvia_pct (0 = seco, 100 = lluvia fuerte; desde 30 está lloviendo, menciónalo porque hará subir el río). "
    "Escribe UN solo mensaje en español muy sencillo, de máximo 50 palabras: qué pasa, cuánto tiempo hay (si hay dato) y qué hacer. "
    "Empieza con una palabra de estado en mayúsculas (TRANQUILO, ATENCIÓN o PELIGRO). Usa solo los datos del JSON: no inventes cifras ni menciones servicios de emergencia. Solo el mensaje.";
  JsonObject usu = m.add<JsonObject>(); usu["role"] = "user"; usu["content"] = j;
  String cuerpo; serializeJson(req, cuerpo);

  WiFiClientSecure c; c.setInsecure();   // shortcut: sin validar certificado
  HTTPClient h; h.setConnectTimeout(LLM_TIMEOUT_MS); h.setTimeout(LLM_TIMEOUT_MS);
  if (!h.begin(c, LLM_URL)) return "";
  h.addHeader("Content-Type", "application/json");
  h.addHeader("Authorization", String("Bearer ") + LLM_API_KEY);
  unsigned long t0 = millis();
  int code = h.POST(cuerpo);
  String resp = code == 200 ? h.getString() : "";
  h.end();
  if (resp.isEmpty()) { Serial.printf("LLM %s: fallo (http %d)\n", modelo, code); return ""; }
  JsonDocument filtro; filtro["choices"][0]["message"]["content"] = true;
  JsonDocument r;
  if (deserializeJson(r, resp, DeserializationOption::Filter(filtro))) { Serial.println("LLM: respuesta ilegible"); return ""; }
  if (!r["choices"][0]["message"]["content"].is<const char*>()) { Serial.println("LLM: sin contenido"); return ""; }
  String t = r["choices"][0]["message"]["content"].as<String>(); t.trim();
  Serial.printf("LLM %s: %lu ms\n", modelo, millis() - t0);
  return t;
}

String avisoPara(const char* j) {
  struct Modelo { const char* nombre; const char* razonamiento; };
  static const Modelo modelos[] = LLM_MODELOS;
  for (const Modelo& m : modelos) {
    String t = preguntarLLM(j, m.nombre, m.razonamiento);
    if (t.length() > 10) return t;
  }
  return plantilla(j);
}

const char AYUDA[] = "Comandos:\n/help - esta lista\n/link - direccion del panel web\n/estado - lectura actual\n/aviso - aviso redactado por la IA con la lectura actual\n/sigue - mandar una lectura cada 2 s\n/para - dejar de mandarlas\n\nTe aviso solo cuando cambie el estado del rio.";

void responder(const String& chat, String cmd) {
  cmd.toLowerCase();
  int f = cmd.indexOf(' ');  if (f > 0) cmd = cmd.substring(0, f);
  f = cmd.indexOf('@');      if (f > 0) cmd = cmd.substring(0, f);   // /help@mi_bot -> /help
  char buf[200];
  if (cmd == "/help" || cmd == "/start") enviar(AYUDA, chat);
  else if (cmd == "/link") enviar("Panel: " + enlacePanel() + " (o http://guardian.local)\nSin internet: conectate al Wi-Fi Guardian-Tsachila y abre http://192.168.4.1", chat);
  else if (cmd == "/estado") enviar(datoFresco(buf) ? resumen(buf) : "Nodo sin senal", chat);
  else if (cmd == "/aviso") enviar(datoFresco(buf) ? avisoPara(buf) : "Nodo sin senal", chat);
  else if (cmd == "/para") { avisos = false; enviar("Listo, ya no mando lecturas cada 2 s (los avisos por cambio de estado siguen). Usa /sigue para reanudar.", chat); }
  else if (cmd == "/sigue") { avisos = true; enviar("Mando una lectura cada 2 s. Usa /para para detenerlo.", chat); }
  else if (cmd.startsWith("/")) enviar("Comando no reconocido. Usa /help", chat);
}

// Pregunta a Telegram si hay mensajes nuevos (sondeo). Los que ya estaban al arrancar se ignoran.
void revisarMensajes() {
  static long ultimo = 0; static bool primera = true;
  if (!http.begin(cli, api("getUpdates") + "?limit=5&offset=" + String(ultimo + 1))) return;
  if (http.GET() != 200) { cli.stop(); http.end(); return; }
  String r = http.getString(); http.end();
  // shortcut: JSON leído a mano (formato fijo de Telegram); si falla, ArduinoJson
  for (int pos = 0; (pos = r.indexOf("\"update_id\":", pos)) >= 0; ) {
    pos += 12;
    ultimo = r.substring(pos, r.indexOf(',', pos)).toInt();
    int sig = r.indexOf("\"update_id\":", pos);
    String u = r.substring(pos, sig < 0 ? r.length() : sig);
    int c = u.indexOf("\"chat\":{\"id\":"), t = u.indexOf("\"text\":\"");
    if (primera || c < 0 || t < 0) continue;
    responder(u.substring(c + 13, u.indexOf(',', c)), u.substring(t + 8, u.indexOf('"', t + 8)));
  }
  primera = false;
}

void tareaRed(void*) {
  cli.setInsecure();   // shortcut: sin validar certificado; poner CA si hace falta
  http.setReuse(true); http.setTimeout(6000);
  String ipAnunciada;
  unsigned long ultRev = 0, ultAviso = 0, ultAlerta = 0;
  unsigned long ultBusqueda = 0;
  String estadoAvisado; bool inicio = false;
  char buf[200];
  for (;;) {
    vTaskDelay(200 / portTICK_PERIOD_MS);
    if (!internetActivo) {   // apagado a mano: soltar la red y no buscar
      if (WiFi.status() == WL_CONNECTED) { WiFi.disconnect(); Serial.println("Internet APAGADO a mano"); }
      ipAnunciada = ""; ultBusqueda = 0;
      continue;
    }
    // Sin red: buscar al arrancar y luego cada 20 s. Escanear mueve la radio de canal y corta el panel y ESP-NOW.
    if (WiFi.status() != WL_CONNECTED && ultBusqueda && millis() - ultBusqueda < 20000) { ipAnunciada = ""; continue; }
    if (WiFi.status() != WL_CONNECTED) ultBusqueda = millis();
    if (wifiMulti.run(8000) != WL_CONNECTED) { ipAnunciada = ""; continue; }   // busca cualquiera de las redes conocidas
    String ip = WiFi.localIP().toString();
    if (ip != ipAnunciada) {   // conectó (o cambió de red): publicar el link y el menú de comandos
      ipAnunciada = ip;
      MDNS.begin("guardian");
      postJson("setMyCommands", "{\"commands\":[{\"command\":\"help\",\"description\":\"Lista de comandos\"},{\"command\":\"link\",\"description\":\"Direccion del panel web\"},{\"command\":\"estado\",\"description\":\"Lectura actual\"},{\"command\":\"aviso\",\"description\":\"Aviso de la IA con la lectura actual\"},{\"command\":\"sigue\",\"description\":\"Lecturas cada 2 s\"},{\"command\":\"para\",\"description\":\"Dejar las lecturas\"}]}");
      enviar("Gateway conectado a " + WiFi.SSID() + "\nPanel: " + enlacePanel() + " (o http://guardian.local)\nSin internet: Wi-Fi Guardian-Tsachila y http://192.168.4.1\nEscribe /help para ver los comandos");
    }
    if (millis() - ultRev >= 3000) { ultRev = millis(); revisarMensajes(); }
    if (datoFresco(buf)) {   // aviso con IA cuando CAMBIA el estado (la primera lectura no avisa)
      String e = estadoDeJson(buf);
      if (!inicio) { estadoAvisado = e; inicio = true; }
      else if (e != estadoAvisado && millis() - ultAlerta >= TELEGRAM_MIN_MS) {
        ultAlerta = millis();
        estadoAvisado = enviar(avisoPara(buf)) == 200 ? e : "";   // si no se pudo enviar, se reintenta
      }
    }
    if (avisos && millis() - ultAviso >= TELEGRAM_CADA_MS && datoFresco(buf)) { ultAviso = millis(); enviar(resumen(buf)); }
  }
}

void setup() {
  // Lo primero: salidas en bajo, para que el pin de la alarma no quede flotando.
  for (int p : {LED_VERDE, LED_AMARILLO, LED_ROJO, ALARMA}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  Serial.begin(115200);
  pinMode(BOTON_INTERNET, INPUT_PULLUP);
  ultimoDato = xQueueCreate(1, 200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);
  // Diagnóstico: por qué no conecta (201 = no ve la red, 15/204 = clave o router saturado, 2/202 = autenticación)
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t i) { Serial.printf("WiFi desconectado, motivo %d\n", i.wifi_sta_disconnected.reason); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);   // solo se reconecta la tarea de red, para poder apagarlo a mano
  WiFi.softAP("Guardian-Tsachila", "rio12345");   // red propia: el panel se ve en http://192.168.4.1 aunque no haya internet
  for (const Red& r : REDES) wifiMulti.addAP(r.ssid, r.pass);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_register_recv_cb(alRecibir);
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient* c, AwsEventType t, void*, uint8_t*, size_t) {
    char buf[200];
    if (t == WS_EVT_CONNECT && xQueuePeek(ultimoDato, buf, 0)) c->text(buf);   // el que entra ve el último dato
  });
  servidor.addHandler(&ws);
  servidor.on("/internet", HTTP_GET, [](AsyncWebServerRequest* r) {   // solo informa; el control es el pulsador físico
    r->send(200, "application/json", String("{\"internet\":") + (internetActivo ? "true" : "false") + ",\"conectado\":" + (WiFi.status() == WL_CONNECTED ? "true" : "false") + "}");
  });
  servidor.on("/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", WEB_INDEX); });
  servidor.begin();
  xTaskCreatePinnedToCore(tareaRed, "red", 20480, nullptr, 1, nullptr, 0);
}

// LED según el estado del último dato; alarma solo en rojo. Sin señal del nodo: todo apagado.
void actualizarSalidas() {
  char buf[200];
  bool vivo = datoFresco(buf);
  bool rojo = vivo && strstr(buf, "\"estado\":\"rojo\"");
  bool amarillo = vivo && strstr(buf, "\"estado\":\"amarillo\"");
  digitalWrite(LED_ROJO, rojo);
  digitalWrite(LED_AMARILLO, amarillo);
  digitalWrite(LED_VERDE, vivo && !rojo && !amarillo);
  // En rojo: pitidos de 0,5 s (se oye igual que continuo y es menos molesto)
  bool suena = rojo && (millis() / 500) % 2 == 0;
  static bool antes = false;
  if (suena != antes) {
    antes = suena;
    if (PIEZO_PASIVO) { if (suena) tone(ALARMA, TONO_HZ); else noTone(ALARMA); }
    else digitalWrite(ALARMA, suena);
  }
}

void loop() {
  static unsigned long t = 0, enviados = 0;
  actualizarSalidas();
  if (paquetes != enviados) {   // llegó un dato nuevo: al panel
    enviados = paquetes;
    char buf[200];
    if (xQueuePeek(ultimoDato, buf, 0)) ws.textAll(buf);
  }
  ws.cleanupClients();
  // Pulsador: hay que MANTENERLO 1 s (una interferencia o un roce no lo cambian). Un cambio por pulsación.
  static unsigned long pulsadoDesde = 0; static bool hecho = false;
  if (digitalRead(BOTON_INTERNET) == LOW) {
    if (!pulsadoDesde) pulsadoDesde = millis();
    if (!hecho && millis() - pulsadoDesde >= 1000) {
      hecho = true; internetActivo = !internetActivo;
      Serial.printf("Pulsador: internet %s\n", internetActivo ? "ENCENDIDO" : "APAGADO");
    }
  } else { pulsadoDesde = 0; hecho = false; }
  delay(50);
  if (millis() - t < 5000) return;
  t = millis();
  Serial.printf("=== GATEWAY | MAC %s | canal %d | wifi %s | panel http://%s | nodo %s ===\n", WiFi.macAddress().c_str(), WiFi.channel(),
                WiFi.status() == WL_CONNECTED ? (WiFi.SSID() + " " + WiFi.localIP().toString()).c_str() : (internetActivo ? "sin conexion" : "internet APAGADO"), WiFi.softAPIP().toString().c_str(),
                ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS ? "recibiendo" : "sin senal");
}
