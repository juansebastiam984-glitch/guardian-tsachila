// GATEWAY: recibe el JSON del nodo por ESP-NOW y lo manda a Telegram cada TELEGRAM_CADA_MS.
// El envío (HTTPS, lento) va en una tarea en el núcleo 0; el núcleo 1 (loop) nunca espera a Telegram.
#include <WiFi.h>
#include <esp_now.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "secrets.h"

const int CANAL = 4;                         // mismo canal que el nodo; WiFi.begin lo fuerza en el router
const unsigned long TELEGRAM_CADA_MS = 2000;
const unsigned long DATO_VIEJO_MS = 5000;    // sin paquetes durante este tiempo = nodo sin señal

QueueHandle_t ultimoDato;                    // largo 1 con overwrite: siempre el JSON más reciente
volatile unsigned long ultimoMs = 0;

void alRecibir(const esp_now_recv_info_t*, const uint8_t* datos, int largo) {
  char buf[200];
  if (largo <= 0 || largo >= (int)sizeof buf) return;
  memcpy(buf, datos, largo); buf[largo] = 0;
  xQueueOverwrite(ultimoDato, buf);
  ultimoMs = millis();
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
  Serial.begin(115200);
  ultimoDato = xQueueCreate(1, 200);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS, CANAL);   // fuerza el canal: varios puntos de acceso comparten el nombre
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_register_recv_cb(alRecibir);
  xTaskCreatePinnedToCore(tareaTelegram, "telegram", 12288, nullptr, 1, nullptr, 0);
}

void loop() {
  static unsigned long t = 0;
  if (millis() - t < 5000) return;
  t = millis();
  Serial.printf("=== GATEWAY | MAC %s | canal %d | wifi %s | nodo %s ===\n", WiFi.macAddress().c_str(), WiFi.channel(),
                WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "sin conexion",
                ultimoMs && millis() - ultimoMs < DATO_VIEJO_MS ? "recibiendo" : "sin senal");
}
