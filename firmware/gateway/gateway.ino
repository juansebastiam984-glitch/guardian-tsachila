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
#include "secrets.h"
#include "web_index.h"

// Pines (ver docs/esquema.md)
const int LED_VERDE = 25, LED_AMARILLO = 26, LED_ROJO = 27, ALARMA = 23;   // ALARMA: piezo directo al pin y a GND
const bool PIEZO_PASIVO = true;   // true: piezo que necesita tono (lo normal en un disco suelto); false: zumbador activo (suena con solo 3 V)
const int TONO_HZ = 2500;
const unsigned long TELEGRAM_CADA_MS = 2000;
const unsigned long DATO_VIEJO_MS = 5000;    // sin paquetes durante este tiempo = nodo sin señal

struct Red { const char* ssid; const char* pass; };
const Red REDES[] = REDES_WIFI;
WiFiMulti wifiMulti;

QueueHandle_t ultimoDato;                    // largo 1 con overwrite: siempre el JSON más reciente
volatile unsigned long ultimoMs = 0;
volatile unsigned long paquetes = 0;         // cuenta de paquetes: el loop los reenvía al panel (no se toca el WebSocket desde el callback)
volatile bool avisos = true;                 // false tras /para: no manda lecturas automáticas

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
  String s = "Distancia: " + String(dist, 1) + " cm | nivel " + String(nivel, 1) + " cm | sube " + String(vel, 1) + " cm/min | ";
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

void enviar(const String& texto, const String& chat = TELEGRAM_CHAT_ID) {   // texto sin comillas dobles; "\\n" = salto de línea
  int code = postJson("sendMessage", "{\"chat_id\":\"" + chat + "\",\"text\":\"" + texto + "\"}");
  Serial.printf("Telegram %d: %s\n", code, texto.c_str());
}

String enlacePanel() { return "http://" + WiFi.localIP().toString(); }

const char AYUDA[] = "Comandos:\\n/help - esta lista\\n/link - direccion del panel web\\n/estado - lectura actual\\n/para - dejar de mandar lecturas cada 2 s\\n/sigue - reanudar las lecturas";

void responder(const String& chat, String cmd) {
  cmd.toLowerCase();
  int f = cmd.indexOf(' ');  if (f > 0) cmd = cmd.substring(0, f);
  f = cmd.indexOf('@');      if (f > 0) cmd = cmd.substring(0, f);   // /help@mi_bot -> /help
  char buf[200];
  if (cmd == "/help" || cmd == "/start") enviar(AYUDA, chat);
  else if (cmd == "/link") enviar("Panel: " + enlacePanel() + " (o http://guardian.local)\\nSin internet: conectate al Wi-Fi Guardian-Tsachila y abre http://192.168.4.1", chat);
  else if (cmd == "/estado") enviar(datoFresco(buf) ? resumen(buf) : "Nodo sin senal", chat);
  else if (cmd == "/para") { avisos = false; enviar("Listo, ya no mando lecturas automaticas. Usa /sigue para reanudar.", chat); }
  else if (cmd == "/sigue") { avisos = true; enviar("Reanudado: mando una lectura cada 2 s. Usa /para para detenerlo.", chat); }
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
  unsigned long ultRev = 0, ultAviso = 0;
  char buf[200];
  for (;;) {
    vTaskDelay(200 / portTICK_PERIOD_MS);
    if (wifiMulti.run(8000) != WL_CONNECTED) { ipAnunciada = ""; continue; }   // busca cualquiera de las redes conocidas
    String ip = WiFi.localIP().toString();
    if (ip != ipAnunciada) {   // conectó (o cambió de red): publicar el link y el menú de comandos
      ipAnunciada = ip;
      MDNS.begin("guardian");
      postJson("setMyCommands", "{\"commands\":[{\"command\":\"help\",\"description\":\"Lista de comandos\"},{\"command\":\"link\",\"description\":\"Direccion del panel web\"},{\"command\":\"estado\",\"description\":\"Lectura actual\"},{\"command\":\"para\",\"description\":\"Dejar de mandar lecturas\"},{\"command\":\"sigue\",\"description\":\"Reanudar lecturas\"}]}");
      enviar("Gateway conectado a " + WiFi.SSID() + "\\nPanel: " + enlacePanel() + " (o http://guardian.local)\\nSin internet: Wi-Fi Guardian-Tsachila y http://192.168.4.1\\nEscribe /help para ver los comandos");
    }
    if (millis() - ultRev >= 3000) { ultRev = millis(); revisarMensajes(); }
    if (avisos && millis() - ultAviso >= TELEGRAM_CADA_MS && datoFresco(buf)) { ultAviso = millis(); enviar(resumen(buf)); }
  }
}

void setup() {
  // Lo primero: salidas en bajo, para que el pin de la alarma no quede flotando.
  for (int p : {LED_VERDE, LED_AMARILLO, LED_ROJO, ALARMA}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  Serial.begin(115200);
  ultimoDato = xQueueCreate(1, 200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("Guardian-Tsachila", "rio12345");   // red propia: el panel se ve en http://192.168.4.1 aunque no haya internet
  for (const Red& r : REDES) wifiMulti.addAP(r.ssid, r.pass);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_register_recv_cb(alRecibir);
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient* c, AwsEventType t, void*, uint8_t*, size_t) {
    char buf[200];
    if (t == WS_EVT_CONNECT && xQueuePeek(ultimoDato, buf, 0)) c->text(buf);   // el que entra ve el último dato
  });
  servidor.addHandler(&ws);
  servidor.on("/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", WEB_INDEX); });
  servidor.begin();
  xTaskCreatePinnedToCore(tareaRed, "red", 16384, nullptr, 1, nullptr, 0);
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
  delay(50);
  if (millis() - t < 5000) return;
  t = millis();
  Serial.printf("=== GATEWAY | MAC %s | canal %d | wifi %s | panel http://%s | nodo %s ===\n", WiFi.macAddress().c_str(), WiFi.channel(),
                WiFi.status() == WL_CONNECTED ? (WiFi.SSID() + " " + WiFi.localIP().toString()).c_str() : "sin conexion", WiFi.softAPIP().toString().c_str(),
                ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS ? "recibiendo" : "sin senal");
}
