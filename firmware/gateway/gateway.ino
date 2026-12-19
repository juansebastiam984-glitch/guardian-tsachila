// GATEWAY: recibe el JSON del nodo por ESP-NOW (el nodo lo manda a la MAC de esta placa) y lo manda a Telegram cada TELEGRAM_CADA_MS.
// El envío (HTTPS, lento) va en una tarea en el núcleo 0; el núcleo 1 (loop) nunca espera a Telegram.
#include <WiFi.h>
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

QueueHandle_t ultimoDato;                    // largo 1 con overwrite: siempre el JSON más reciente
volatile unsigned long ultimoMs = 0;
volatile unsigned long paquetes = 0;         // cuenta de paquetes: el loop los reenvía al panel (no se toca el WebSocket desde el callback)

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

// Lectura a mano del JSON del nodo (formato fijo). shortcut: para el panel y el LLM se usará ArduinoJson.
String resumen(const char* j) {
  float nivel = 0, vel = 0, eta = 0, dist = -1; char estado[12] = "?";
  sscanf(j, "{\"nodo\":%*d,\"nivel_cm\":%f,\"velocidad_cm_min\":%f,\"eta_min\":%f,\"estado\":\"%11[^\"]", &nivel, &vel, &eta, estado);
  const char* d = strstr(j, "\"distancia_cm\":"); if (d) dist = atof(d + 15);
  String s = "Distancia: " + String(dist, 1) + " cm | nivel " + String(nivel, 1) + " cm | sube " + String(vel, 1) + " cm/min | ";
  s += eta < 0 ? "no sube" : "faltan " + String(eta, 1) + " min";
  return s + " | " + estado;
}

void tareaTelegram(void*) {
  static WiFiClientSecure cli; cli.setInsecure();   // shortcut: sin validar certificado; poner CA si hace falta
  static HTTPClient http; http.setReuse(true); http.setTimeout(6000);
  char buf[200];
  for (;;) {
    vTaskDelay(TELEGRAM_CADA_MS / portTICK_PERIOD_MS);
    if (WiFi.status() != WL_CONNECTED || !ultimoMs || millis() - ultimoMs > DATO_VIEJO_MS) continue;
    if (!xQueuePeek(ultimoDato, buf, 0)) continue;
    String texto = resumen(buf);
    if (!http.begin(cli, String("https://api.telegram.org/bot") + TELEGRAM_TOKEN + "/sendMessage")) continue;
    http.addHeader("Content-Type", "application/json");
    int code = http.POST("{\"chat_id\":\"" TELEGRAM_CHAT_ID "\",\"text\":\"" + texto + "\"}");
    Serial.printf("Telegram %d: %s\n", code, texto.c_str());
    if (code != 200) cli.stop();
    http.end();
  }
}

void setup() {
  // Lo primero: salidas en bajo. Sin esto el pin de la alarma queda flotando y el transistor puede conducir.
  for (int p : {LED_VERDE, LED_AMARILLO, LED_ROJO, ALARMA}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  Serial.begin(115200);
  ultimoDato = xQueueCreate(1, 200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("Guardian-Tsachila", "rio12345");   // red propia: el panel se ve en http://192.168.4.1 aunque no haya internet
  WiFi.begin(WIFI_SSID, WIFI_PASS);   // el canal lo decide el router; el nodo lo busca solo
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_register_recv_cb(alRecibir);
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient* c, AwsEventType t, void*, uint8_t*, size_t) {
    char buf[200];
    if (t == WS_EVT_CONNECT && xQueuePeek(ultimoDato, buf, 0)) c->text(buf);   // el que entra ve el último dato
  });
  servidor.addHandler(&ws);
  servidor.on("/", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(200, "text/html", WEB_INDEX); });
  servidor.begin();
  xTaskCreatePinnedToCore(tareaTelegram, "telegram", 12288, nullptr, 1, nullptr, 0);
}

// LED según el estado del último dato; alarma solo en rojo. Sin señal del nodo: todo apagado.
void actualizarSalidas() {
  char buf[200];
  bool vivo = ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS && xQueuePeek(ultimoDato, buf, 0);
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
                WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "sin conexion", WiFi.softAPIP().toString().c_str(),
                ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS ? "recibiendo" : "sin senal");
}
