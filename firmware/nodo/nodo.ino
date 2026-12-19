// NODO de campo: mide el nivel con el HC-SR04, calcula velocidad y tiempo restante, y lo manda por ESP-NOW
// al gateway como el JSON del contrato. No usa Wi-Fi de router. El canal de radio lo decide el router del
// gateway y puede cambiar solo, así que el nodo lo BUSCA: si el gateway no confirma, recorre los canales 1-13.
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "calculo.h"

// ---- Pines (ESP32 DevKit) ----
const int TRIG = 5, ECHO = 18;   // ECHO con divisor 1k + 2k
const int LLUVIA = 34;           // salida AO del módulo de lluvia (alimentado a 3V3). ADC1: funciona con la radio encendida

// ---- Calibración: AJUSTAR EN EL SITIO ----
const float ALTURA_SENSOR_CM = 65;   // distancia del sensor al fondo del balde (nivel 0): 65 cm; el balde mide 30 cm de alto
const float NIVEL_MEDIO_CM = 10;     // desde aquí: zona media (amarillo)
const float NIVEL_ALTO_CM  = 20;     // desde aquí: zona alta (rojo)
const float NIVEL_CRITICO_CM = 27;   // para el tiempo restante; 3 cm antes de desbordar el balde (el HC-SR04 no mide bien a menos de ~2 cm)
const float VEL_MIN_CM_MIN   = 0.5;  // por debajo de esto se considera que el agua no sube
const float AMARILLO_MIN = 30, ROJO_MIN = 10;   // umbrales del contrato
const int   N_MUESTRAS = 15;         // ventana para la velocidad (1 muestra por segundo)
const int   NODO_ID = 1;

const uint8_t GATEWAY_MAC[6] = {0xB4, 0xA6, 0x4A, 0x72, 0x41, 0x78};   // cambiar si se cambia la placa del gateway; sin cifrar (shortcut)
int canal = 1;
int fallos = 0;
volatile int envioOk = -1;   // -1 esperando, 1 el gateway confirmó, 0 no llegó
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

void alEnviar(const esp_now_send_info_t*, esp_now_send_status_t estado) { envioOk = estado == ESP_NOW_SEND_SUCCESS; }

// Manda y espera la confirmación del gateway (hasta 100 ms).
bool enviar(const char* json) {
  envioOk = -1;
  if (esp_now_send(GATEWAY_MAC, (const uint8_t*)json, strlen(json)) != ESP_OK) return false;
  for (int i = 0; i < 100 && envioOk == -1; i++) delay(1);
  return envioOk == 1;
}

void usarCanal(int c) { canal = c; esp_wifi_set_channel(canal, WIFI_SECOND_CHAN_NONE); }

// Prueba los canales 1-13 a partir del actual hasta que el gateway confirme.
bool buscarCanal(const char* json) {
  for (int i = 0; i < 13; i++) {
    usarCanal(canal % 13 + 1);
    if (enviar(json)) return true;
  }
  return false;
}

void presentarse() {
  Serial.printf("=== NODO | MAC %s | canal %d | sensor TRIG=%d ECHO=%d lluvia=%d ===\n", WiFi.macAddress().c_str(), canal, TRIG, ECHO, LLUVIA);
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);
  WiFi.mode(WIFI_STA); WiFi.disconnect();
  usarCanal(canal);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW: fallo al iniciar");
  esp_now_register_send_cb(alEnviar);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, GATEWAY_MAC, 6); peer.channel = 0; peer.encrypt = false;   // canal 0 = el actual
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
  // El tiempo restante solo avisa hasta amarillo (con la mano o una ola la velocidad se dispara y daría rojo falso);
  // el rojo lo da la zona alta. Y el estado sube un escalón por lectura.
  const char* porEta = estadoDe(eta, AMARILLO_MIN, ROJO_MIN);
  if (porEta[0] == 'r') porEta = "amarillo";
  static const char* anterior = "verde";
  const char* estado = subirUnEscalon(anterior, peorEstado(porEta, estadoNivel(nivel, NIVEL_MEDIO_CM, NIVEL_ALTO_CM)));
  anterior = estado;

  // Lluvia: el módulo da ~4095 con la placa seca y baja al mojarse -> 0 % seco, 100 % muy mojado
  int lluvia = constrain(map(analogRead(LLUVIA), 4095, 0, 0, 100), 0, 100);

  char json[180];
  snprintf(json, sizeof json, "{\"nodo\":%d,\"nivel_cm\":%.1f,\"velocidad_cm_min\":%.1f,\"eta_min\":%.1f,\"estado\":\"%s\",\"distancia_cm\":%.1f,\"lluvia_pct\":%d}",
           NODO_ID, nivel, vel < 0 ? 0.0f : vel, eta, estado, d, lluvia);   // distancia_cm: campo extra (opcional) para calibrar
  if (enviar(json)) fallos = 0;
  else if (++fallos >= 3) { Serial.println("gateway no responde: buscando canal..."); if (buscarCanal(json)) fallos = 0; }
  Serial.printf("%s | canal %d | %s\n", json, canal, fallos ? "SIN CONFIRMAR" : "enviado");
}
