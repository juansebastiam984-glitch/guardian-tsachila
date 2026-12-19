# Pruebas

| Módulo | Prueba | Resultado |
|---|---|---|
| Nodo: cálculo (pendiente, tiempo restante, estado) | `g++ -I firmware/nodo tests/calculo_test.cpp -o /tmp/calculo_test && /tmp/calculo_test` | OK en el PC |
| Nodo: compilación | `arduino-cli compile -b esp32:esp32:esp32 firmware/nodo` | OK |
| Nodo: sensor en la placa | Subido a la DevKit; monitor serie a 115200 | 1.ª vez: «sin eco» siempre (error de cableado). Tras corregirlo: `distancia_cm` 23,4–23,7 y el JSON se imprime. OK |
| Nodo: calibración (`ALTURA_SENSOR_CM`, `NIVEL_CRITICO_CM`) | Pendiente: medir en el montaje real | Provisional: los valores actuales dan «rojo» con el sensor a 23 cm |
| Nodo → Gateway por ESP-NOW (envío a la MAC, búsqueda de canal) | Las dos DevKit, monitor serie de cada una | OK: el nodo imprime `enviado` y el gateway recibe (13:10). Ojo: el nodo quedó en canal 1 y el gateway en el 2; canales vecinos se solapan y llega, pero no se ha forzado un canal lejano |
| Gateway: compilación | `arduino-cli compile -b esp32:esp32:esp32 firmware/gateway` | OK |
| Gateway: Telegram cada 2 s | Gateway en `SEIVACLUB1`; moviendo la mano delante del sensor | OK: `Telegram 200` con la distancia, el nivel y el estado (verde con ~50 cm, rojo con 3 cm) |
| Gateway: LED y alarma | Código escrito (LED por estado, alarma en rojo, pines en bajo al arrancar). La alarma sonaba sin parar con el programa anterior porque el pin 23 quedaba flotando | Pendiente de confirmar a ojo con el montaje |
| Gateway: panel web, LLM | No escritos todavía | — |

## Cómo se prueba cada cosa
- Nodo: cargar `firmware/nodo`, abrir el monitor serie y ver el JSON; tapar y destapar el sensor y mirar cómo cambian `nivel_cm` y `estado`.
- Gateway: copiar `secrets.example.h` a `secrets.h`, rellenar, cargar y ver que llega un mensaje a Telegram cada 2 s con el nodo encendido.
