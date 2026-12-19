// Configuración no secreta del gateway. Las claves van en secrets.h.
#pragma once

// ---- LLM: proveedor y modelo (API compatible con OpenAI; aquí Groq) ----
#define LLM_URL        "https://api.groq.com/openai/v1/chat/completions"
// Modelos en orden: el plan gratuito de Groq da 100 peticiones al día POR MODELO; si uno se agota (429), se usa el siguiente.
// Segundo campo: reasoning_effort ("" = no se envía). gpt-oss-120b NECESITA "low" o devuelve el mensaje vacío.
#define LLM_MODELOS    { {"openai/gpt-oss-120b", "low"}, {"qwen/qwen3.8-27b", ""} }
#define LLM_TIMEOUT_MS 6000         // si tarda más, se usa la plantilla fija

// ---- Telegram ----
#define TELEGRAM_MIN_MS 4000UL      // tiempo mínimo entre avisos por cambio de estado (anti-spam)
