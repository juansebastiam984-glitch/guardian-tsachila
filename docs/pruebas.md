# Pruebas

| Módulo | Prueba | Resultado |
|---|---|---|
| Nodo: cálculo (pendiente, tiempo restante, estado) | `g++ -I firmware/nodo tests/calculo_test.cpp -o /tmp/calculo_test && /tmp/calculo_test` | OK en el PC |
| Nodo: compilación | `arduino-cli compile -b esp32:esp32:esp32 firmware/nodo` | OK |
| Nodo: sensor en la placa | Subido a la DevKit; monitor serie a 115200 | 1.ª vez: «sin eco» siempre (error de cableado). Tras corregirlo: `distancia_cm` 23,4–23,7 y el JSON se imprime. OK |
| Nodo: zonas de nivel (`estadoNivel`, `peorEstado`) | `tests/calculo_test.cpp` | OK en el PC |
| Nodo: el estado sube un escalón por lectura y el tiempo restante llega solo hasta amarillo (`subirUnEscalon`) | `tests/calculo_test.cpp` | OK en el PC. Motivo: moviendo la mano la velocidad se disparaba y el estado saltaba de verde a rojo |
| Nodo: calibración del depósito de la prueba (40 cm: normal <13, medio 13–27, alto >27) | Subido al nodo (14:05). Con el sensor apuntando a 182 cm: nivel 0, verde | Falta ver amarillo y rojo en el montaje con el nivel subiendo |
| Nodo → Gateway por ESP-NOW (envío a la MAC, búsqueda de canal) | Las dos DevKit, monitor serie de cada una | OK: el nodo imprime `enviado` y el gateway recibe (13:10). Ojo: el nodo quedó en canal 1 y el gateway en el 2; canales vecinos se solapan y llega, pero no se ha forzado un canal lejano |
| Gateway: compilación | `arduino-cli compile -b esp32:esp32:esp32 firmware/gateway` | OK |
| Gateway: Telegram cada 2 s | Gateway en `SEIVACLUB1`; moviendo la mano delante del sensor | OK: `Telegram 200` con la distancia, el nivel y el estado (verde con ~50 cm, rojo con 3 cm) |
| Gateway: LED y alarma | Código escrito (LED por estado, alarma en rojo, pines en bajo al arrancar). La alarma sonaba sin parar con el programa anterior porque el pin 23 quedaba flotando | Pendiente de confirmar a ojo con el montaje |
| Panel web servido por el gateway | `curl http://192.168.100.124/` y captura en Firefox con `?sim` | OK: HTTP 200, 6,5 KB, diseño correcto en pantalla de celular |
| Panel web: WebSocket con datos reales | Cliente WebSocket (python `websockets`) a `ws://192.168.100.124/ws` | OK: llegan los JSON del nodo cada ~1 s (13:50) |
| Panel web: estados amarillo/rojo, cuenta regresiva, gráfico, «nodo sin señal» | Pendiente de ver en el navegador con datos reales | Sin probar; el modo `?sim` los recorre en ~2 min |
| Gateway: varias redes Wi-Fi + link a Telegram al conectar | Gateway reiniciado en `SEIVACLUB1` (13:55) | OK: conecta y manda a Telegram `Panel: http://192.168.100.124 (o http://guardian.local)` (HTTP 200) |
| Comandos de Telegram (`/help`, `/link`, `/estado`, `/para`, `/sigue`) | Pendiente: escribirle al bot desde el celular | Sin probar |
| Gateway: aviso con LLM (Groq `openai/gpt-oss-120b`) al cambiar de estado | Gateway subido (14:20); un cambio de estado del nodo al mover la mano | OK: llegó a Telegram (`200`) un aviso en español redactado por el LLM, 2,0 s de latencia. Ejemplo real: «ATENCIÓN: el nivel del río está en 19.4 cm y sube a 28.6 cm/min. Quedan aproximadamente 0.5 min…» |
| Gateway sin ninguna red Wi-Fi (modo sin internet) | Gateway con solo el hotspot del teléfono, que sale en 5 GHz y la ESP32 no puede usar; 45 s de registro | Defecto hallado: escaneaba sin parar y la radio saltaba de canal. Corregido (busca al arrancar y luego cada 60 s). Después: 44 de 45 paquetes confirmados, gateway fijo en el canal 1 |
| Apagar el internet del gateway (lógica) | Endpoint de prueba durante el desarrollo; registro serie | OK: al apagar suelta el router (`internet APAGADO a mano`) y sigue recibiendo al nodo en el mismo canal; al encender reconecta y manda el link a Telegram |
| Pulsador físico para apagar/encender internet (GPIO33 a GND) | Pendiente: cablear el pulsador | Sin probar (el código está; el panel solo muestra el estado) |
| Panel, LED y alarma sin internet, desde el celular en `Guardian-Tsachila` | Pendiente de ver con el celular | Sin probar |
| Sensor de lluvia en el nodo (`lluvia_pct`), panel, Telegram y prompt del LLM | Subido a las dos placas (15:15) | Compila y llega el campo; valores 77–100 % en la primera lectura: pendiente de comprobar con la placa seca y mojada |
| Sensor de lluvia con la placa seca | Registro del nodo, sensor cableado | OK: 0 % estable (los 77–100 % anteriores eran el pin sin conectar) |
| Pulsador de internet (GPIO33) | Pulsado por Juan | OK: cambió de «internet APAGADO» a buscar red. Se encontró que se había apagado solo: ahora hay que mantenerlo 1 s |
| Gateway vuelve a conectar a SEIVACLUB1 (15:25) | Registro con el motivo de desconexión | Falla: motivos 15 y 2 (el router no completa la conexión) con la clave correcta (comparada con la del PC, que sí conecta en 5 GHz). Fallo del router del evento en 2,4 GHz; el panel, LED y alarma siguen |
| Nodo: recalibración para el balde de la demo (sensor a 65 cm del fondo, balde de 30 cm: normal <10, medio 10–20, alto >20; crítico 27) | Subido al nodo | Pendiente de comprobar con agua |
| Gateway: plantilla de respaldo si el LLM falla | Cupo diario de Groq agotado (429, 100 peticiones/día por modelo) | OK sin querer: salió la plantilla y el aviso llegó igual. Se añadió un segundo modelo |
| Segundo modelo cuando el primero da 429 | Registro del gateway | OK: `gpt-oss-120b: fallo (http 429)` → `qwen3.8-27b: 1800 ms` → `Telegram 200` |
| Gateway: plantilla de respaldo si el LLM falla (a propósito) | Pendiente: probar con la clave vacía o sin internet | Sin probar |
| Gateway: comando `/aviso` | Pendiente | Sin probar |

## Cómo se prueba cada cosa
- Nodo: cargar `firmware/nodo`, abrir el monitor serie y ver el JSON; tapar y destapar el sensor y mirar cómo cambian `nivel_cm` y `estado`.
- Gateway: copiar `secrets.example.h` a `secrets.h`, rellenar, cargar y ver que llega un mensaje a Telegram cada 2 s con el nodo encendido.
