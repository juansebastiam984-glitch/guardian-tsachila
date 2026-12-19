// NODO de campo: mide el nivel con el HC-SR04, calcula velocidad y tiempo restante, y lo manda por ESP-NOW
// al gateway como el JSON del contrato. No usa Wi-Fi de router: solo el canal fijo CANAL.
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "calculo.h"

// ---- Pines (ESP32 DevKit) ----
const int TRIG = 5, ECHO = 18;   // ECHO con divisor 1k + 2k

// ---- Calibración: AJUSTAR EN EL SITIO ----
const float ALTURA_SENSOR_CM = 100;  // distancia del sensor al fondo (nivel 0)
const float NIVEL_CRITICO_CM = 80;   // nivel que activa el peligro
const float VEL_MIN_CM_MIN   = 0.5;  // por debajo de esto se considera que el agua no sube
const float AMARILLO_MIN = 30, ROJO_MIN = 10;   // umbrales del contrato
const int   N_MUESTRAS = 15;         // ventana para la velocidad (1 muestra por segundo)
const int   CANAL = 4;               // mismo canal en el gateway
const int   NODO_ID = 1;

const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // shortcut: broadcast, sin cifrar
Muestra ventana[N_MUESTRAS];
int usadas = 0;

// Mediana de 5 lecturas: descarta los saltos del sensor. Devuelve -1 si no hay eco.
float distanciaCm() {
  float v[5]; int n = 0;
  for (int i = 0; i < 5; i++) {
    digitalWrite(TRIG, LOW); delayMicroseconds(2);
    digitalWrite(TRIG, HIGH); delayMicroseconds(10); digitalWrite(TRIG, LOW);
    unsigned long us = pulseIn(ECHO, HIGH, 30000);
    if (us) v[n++] = us / 58.0;
    delay(25);
  }
  if (n == 0) return -1;
  for (int i = 1; i < n; i++) for (int j = i; j > 0 && v[j] < v[j - 1]; j--) { float t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[n / 2];
}

void presentarse() {
  Serial.printf("=== NODO | MAC %s | canal %d | sensor TRIG=%d ECHO=%d ===\n", WiFi.macAddress().c_str(), CANAL, TRIG, ECHO);
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);
  WiFi.mode(WIFI_STA); WiFi.disconnect();
  esp_wifi_set_channel(CANAL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, 6); peer.channel = CANAL; peer.encrypt = false;
  esp_now_add_peer(&peer);
  presentarse();
}

void loop() {
  static unsigned long ultimo = 0, ultPresentacion = 0;
  if (millis() - ultimo < 1000) return;
  ultimo = millis();
  if (millis() - ultPresentacion > 10000) { ultPresentacion = millis(); presentarse(); }

  float d = distanciaCm();
  if (d < 0) { Serial.println("sin eco del sensor"); return; }   // no se manda nada: el gateway mostrará "nodo sin señal"
  float nivel = ALTURA_SENSOR_CM - d; if (nivel < 0) nivel = 0;

  if (usadas == N_MUESTRAS) { memmove(ventana, ventana + 1, sizeof(Muestra) * (N_MUESTRAS - 1)); usadas--; }
  ventana[usadas++] = { millis() / 60000.0f, nivel };
  float vel = pendiente(ventana, usadas);
  float eta = etaMin(nivel, vel, NIVEL_CRITICO_CM, VEL_MIN_CM_MIN);
  const char* estado = estadoDe(eta, AMARILLO_MIN, ROJO_MIN);

  char json[160];
  snprintf(json, sizeof json, "{\"nodo\":%d,\"nivel_cm\":%.1f,\"velocidad_cm_min\":%.1f,\"eta_min\":%.1f,\"estado\":\"%s\",\"distancia_cm\":%.1f}",
           NODO_ID, nivel, vel < 0 ? 0.0f : vel, eta, estado, d);   // distancia_cm: campo extra (opcional) para calibrar
  esp_now_send(BROADCAST, (uint8_t*)json, strlen(json));
  Serial.println(json);
}
