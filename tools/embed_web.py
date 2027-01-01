#!/usr/bin/env python3
"""Embed the common web frontend into firmware flash (no filesystem upload needed)."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
output=root/"firmware/PlugHub/web_assets.h"
with output.open("w",encoding="utf-8") as file:
    file.write("#pragma once\n#include <Arduino.h>\n")
    for name,filename in (("HTML","index.html"),("CSS","style.css"),("JS","app.js")):
        s=(root/"web"/filename).read_text(encoding="utf-8")
        assert ')PANDA"' not in s
        file.write(f'const char ASSET_{name}[] PROGMEM = R"PANDA({s})PANDA";\n')
print(output)
