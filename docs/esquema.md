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


 GPIO23 ────── (+) ALARMA (−) ────── GND     alarma activa de 3 V, conectada directa al pin
```
La alarma va **directa al pin 23, sin transistor**. Se probó con un transistor PN2222A (y con otro de repuesto) y la alarma sonaba sin parar aunque la base no tuviera cable; no se encontró la causa en el tiempo del evento. Límite: una alarma de ~30 mA fuerza el pin (se recomiendan 12 mA, máximo absoluto 40 mA); válido para la demo, no para producción.

Pines provisionales, definidos como constantes en el firmware.

## Sistema
```
 Nodo --ESP-NOW (canal 4, sin Wi-Fi)--> Gateway --> LED + alarma + panel web (siempre)
                                                \--> Telegram + LLM (si hay internet)
```
Alimentación: power bank por USB en cada placa.
