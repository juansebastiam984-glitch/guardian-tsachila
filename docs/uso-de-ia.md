# Uso de IA

| Herramienta | Para qué | Cómo se verificó |
|---|---|---|
| Claude Code (Anthropic) | Escribir y explicar código del proyecto | Se registra aquí cada módulo, con su prueba en `docs/pruebas.md` |
| Claude Code | Firmware del nodo (medición, ETA, ESP-NOW) y del gateway (ESP-NOW → Telegram en el núcleo 0) | Prueba del cálculo en el PC; compilado; nodo probado en la placa (ver `docs/pruebas.md`); gateway sin probar |
| Groq, `openai/gpt-oss-120b` | Redactar el aviso en español sencillo a partir de la lectura | Llamada de prueba desde el PC antes de usarla en la placa; si el LLM falla o tarda se usa una plantilla fija, así el aviso siempre sale |

Hallazgo verificado: este modelo necesita `reasoning_effort: low`, si no devuelve el mensaje vacío.

## Detalle del módulo del LLM
- Proveedor y modelo en `firmware/gateway/config.h` (`LLM_URL`, `LLM_MODELOS`: gpt-oss-120b y, si se agota su cupo gratuito de 100 avisos al día, qwen3.8-27b); la clave en `secrets.h` (no se sube).
- Se llama solo cuando cambia el estado, con un tiempo mínimo de 4 s entre avisos.
- Timeout de 6 s; si falla o tarda se usa una plantilla fija con los mismos datos, así que el aviso siempre sale.
- Verificación: antes de usarlo en la placa se probó la llamada desde el PC (lista de modelos y una respuesta con la latencia medida), y en la placa se comprobó en el registro serie y en Telegram.
- Hallazgo: con `reasoning_effort` por defecto el modelo devuelve el mensaje vacío; se fuerza `low`.
