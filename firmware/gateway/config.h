// Configuración no secreta del gateway. Las claves van en secrets.h.
#pragma once

// ---- LLM: proveedor y modelo (API compatible con OpenAI; aquí Groq) ----
#define LLM_URL        "https://api.groq.com/openai/v1/chat/completions"
#define LLM_MODELO     "openai/gpt-oss-120b"
#define LLM_REASONING  "low"        // OBLIGATORIO con este modelo: por defecto gasta todos los tokens razonando y devuelve el mensaje vacío
#define LLM_TIMEOUT_MS 6000         // si tarda más, se usa la plantilla fija

// ---- Telegram ----
#define TELEGRAM_MIN_MS 4000UL      // tiempo mínimo entre avisos por cambio de estado (anti-spam)
