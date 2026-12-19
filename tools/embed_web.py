#!/usr/bin/env python3
"""Incrusta web/index.html en el firmware del gateway (firmware/gateway/web_index.h). Ejecutar tras editar la web."""
import pathlib
raiz = pathlib.Path(__file__).resolve().parent.parent
html = (raiz / "web" / "index.html").read_text(encoding="utf-8")
assert ')rawliteral"' not in html
(raiz / "firmware" / "gateway" / "web_index.h").write_text(
    '// GENERADO por tools/embed_web.py desde web/index.html. No editar a mano.\n#pragma once\n'
    'static const char WEB_INDEX[] PROGMEM = R"rawliteral(' + html + ')rawliteral";\n', encoding="utf-8")
print("web_index.h generado:", len(html), "bytes")
