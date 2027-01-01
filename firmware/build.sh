#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
board="${1:-esp32:esp32:esp32s3}"
if [[ ! -f PlugHub/secrets.h ]]; then
    cp PlugHub/secrets.example.h PlugHub/secrets.h
    echo "Configure PlugHub/secrets.h, then run build.sh again." >&2
    exit 1
fi
python3 ../tools/embed_web.py
arduino-cli compile --fqbn "$board" --output-dir build PlugHub
if [[ -n "${2:-}" ]]; then
    arduino-cli upload -p "$2" --fqbn "$board" --input-dir build PlugHub
fi
