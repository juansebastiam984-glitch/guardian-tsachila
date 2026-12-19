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


 GPIO23 ────── (+) PIEZO (−) ────── GND     piezo conectado directo al pin
```
La alarma es un **piezo directo al pin 23, sin transistor** (consume pocos mA). Antes se probó una alarma activa de 3 V con transistor PN2222A (y otro de repuesto) y sonaba sin parar aunque la base no tuviera cable; no se halló la causa en el tiempo del evento. Piezo pasivo: el programa genera el tono (`tone`); si fuera activo, cambiar `PIEZO_PASIVO` a `false`.

Sensor de lluvia (en el **nodo**): módulo de 4 pines. **VCC → 3V3** (no a 5 V: la salida AO llegaría a 5 V), **GND → GND**, **AO → GPIO34**, DO sin conectar. La placa detectora va al módulo con sus 2 cables. Se envía como `lluvia_pct` (0 seco, 100 muy mojado; desde 30 % se considera que llueve).

Pulsador de «modo sin internet» (opcional, para la demo): un pulsador entre **GPIO33 y GND** (el pin tiene resistencia interna, no hace falta otra). Cada pulsación apaga o enciende el internet del gateway; el panel, los LED y la alarma no se ven afectados.

Pines provisionales, definidos como constantes en el firmware.

## Sistema
```
 Nodo --ESP-NOW (canal 4, sin Wi-Fi)--> Gateway --> LED + alarma + panel web (siempre)
                                                \--> Telegram + LLM (si hay internet)
```
Alimentación: power bank por USB en cada placa.
