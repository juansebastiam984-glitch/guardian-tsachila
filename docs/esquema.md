# Esquema de conexiones

## Nodo (ESP32 DevKit + HC-SR04)
```
   HC-SR04                          ESP32 DevKit (NODO)
 ┌──────────┐
 │ VCC      ├───────────────────── 5V (VIN)
 │ TRIG     ├───────────────────── GPIO5
 │ ECHO     ├──[ 1 kΩ ]──┬──────── GPIO18
 │ GND      ├──────┐     │
 └──────────┘      │   [ 2 kΩ ]
                   │     │
                   └─────┴──────── GND
```
El ECHO saca 5 V; el divisor 1 kΩ + 2 kΩ lo baja a ~3,3 V, que es lo que aguanta la ESP32.

## Gateway (ESP32 DevKit + 3 LED + alarma)
```
 GPIO25 ──[ 220 Ω ]──►|── GND      LED verde
 GPIO26 ──[ 220 Ω ]──►|── GND      LED amarillo
 GPIO27 ──[ 220 Ω ]──►|── GND      LED rojo     (►| = LED, la pata larga hacia la resistencia)

                    3V3 ───────────────┐
                                  ┌────┴────┐
                                  │ ALARMA  │  activa de 3 V (+ arriba)
                                  └────┬────┘
                                       │ colector
 GPIO23 ──[ 1 kΩ ]──────────── base  NPN (2N2222 / BC547)
                                       │ emisor
                                      GND
```
Pines provisionales, definidos como constantes en el firmware.

## Sistema
```
 Nodo --ESP-NOW (canal 4, sin Wi-Fi)--> Gateway --> LED + alarma + panel web (siempre)
                                                \--> Telegram + LLM (si hay internet)
```
Alimentación: power bank por USB en cada placa.
