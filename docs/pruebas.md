# Pruebas

| Módulo | Prueba | Resultado |
|---|---|---|
| Nodo: cálculo (pendiente, tiempo restante, estado) | `g++ -I firmware/nodo tests/calculo_test.cpp -o /tmp/calculo_test && /tmp/calculo_test` | OK en el PC |
| Nodo: compilación | `arduino-cli compile -b esp32:esp32:esp32 firmware/nodo` | OK |
| Nodo: medir con el sensor y mandar por ESP-NOW | Pendiente: cablear y mirar el monitor serie | Sin probar |
