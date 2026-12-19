# Uso de IA

| Herramienta | Para qué | Cómo se verificó |
|---|---|---|
| Claude Code (Anthropic) | Escribir y explicar código del proyecto | Se registra aquí cada módulo, con su prueba en `docs/pruebas.md` |
| Claude Code | Firmware del nodo (medición, ETA, ESP-NOW) y del gateway (ESP-NOW → Telegram en el núcleo 0) | Prueba del cálculo en el PC; compilado; nodo probado en la placa (ver `docs/pruebas.md`); gateway sin probar |
| Groq, `openai/gpt-oss-120b` | Redactar el aviso en español sencillo a partir de la lectura | Llamada de prueba desde el PC antes de usarla en la placa; si el LLM falla o tarda se usa una plantilla fija, así el aviso siempre sale |

Hallazgo verificado: este modelo necesita `reasoning_effort: low`, si no devuelve el mensaje vacío.
