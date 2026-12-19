# Guardián Tsáchila

TsachiTech Fest 2026 · SEIVA Club, Santo Domingo · 19 de diciembre · Temática: **gestión de riesgos y desastres naturales**.

## Problema
Las comunidades junto a los ríos se enteran de una crecida cuando ya es tarde, y muchas soluciones dependen de internet.

## Solución
Un vigilante de ríos barato: mide el nivel del agua, calcula qué tan rápido sube y **cuánto tiempo falta para llegar al nivel crítico**. Avisa con LED, alarma y un panel web local (sin internet). Si hay internet, además avisa por Telegram con un mensaje en lenguaje sencillo redactado por un LLM.

Esquema de conexiones: [docs/esquema.md](docs/esquema.md). Pruebas: [docs/pruebas.md](docs/pruebas.md).

## Cómo correrlo
- **Nodo:** `arduino-cli compile -u -p /dev/ttyUSB0 -b esp32:esp32:esp32 firmware/nodo` (ajustar `ALTURA_SENSOR_CM` y `NIVEL_CRITICO_CM` en el sitio).
- **Gateway:** copiar `firmware/gateway/secrets.example.h` a `secrets.h`, rellenarlo (puede llevar varias redes Wi-Fi: se conecta a la primera que encuentre) y subir `firmware/gateway`. Al conectarse manda el link del panel a Telegram. Comandos del bot: `/help`, `/link`, `/estado`, `/aviso`, `/sigue`, `/para`. El aviso por cambio de estado lo redacta Groq (config en `firmware/gateway/config.h`). Compilar con `esp32:esp32:esp32:PartitionScheme=min_spiffs` (el programa no cabe en la partición por defecto).
- **Panel web:** editar `web/index.html` y ejecutar `python3 tools/embed_web.py` (lo incrusta en `firmware/gateway/web_index.h`). Se abre en `http://<IP del gateway>/` o, sin internet, conectándose al Wi-Fi `Guardian-Tsachila` y entrando a `http://192.168.4.1`. Sin hardware: añadir `?sim` a la dirección.
- Librerías (desde GitHub, no del gestor): `ESP32Async/ESPAsyncWebServer`, `ESP32Async/AsyncTCP` y `bblanchon/ArduinoJson`.
- **Prueba del cálculo en el PC:** `g++ -I firmware/nodo tests/calculo_test.cpp -o /tmp/calculo_test && /tmp/calculo_test`



## Qué trajimos / Qué construimos
**Qué trajimos (declarado):**
- Un bot de Telegram (`@guardian_tsachila_bot`) creado antes en @BotFather. Sin código, solo la cuenta del bot.
- Notas personales de pruebas previas (cómo conectar el sensor, el divisor de voltaje, ESP-NOW). Antes del evento se hizo una prueba de concepto de un sensor ultrasónico con Telegram y ESP-NOW; **ese código se borró y no se reutiliza**: todo el código de este repo se escribe hoy.
- Librerías y APIs de terceros (ESPAsyncWebServer, ArduinoJson, API de Groq para el LLM).

**Qué construimos hoy:** todo el código del nodo, el gateway, el panel web, el módulo de Telegram y el del LLM. El historial de commits muestra el avance. Inicio del trabajo: 19-dic-2026, 12:12.

## Uso de IA
Se usó Claude Code (Anthropic) como asistente de programación y Groq (`openai/gpt-oss-120b`) como LLM para redactar los avisos. Detalle y cómo se verificó en [docs/uso-de-ia.md](docs/uso-de-ia.md).
