#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-esp32s3}" in
  esp32s3) board='esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default' ;;
  esp32s2) board='esp32:esp32:esp32s2:CDCOnBoot=default' ;;
  picow) board='rp2040:rp2040:rpipicow:flash=2097152_262144,usbstack=tinyusb,ipbtstack=ipv4only' ;;
  pico2w) board='rp2040:rp2040:rpipico2w:flash=4194304_262144,usbstack=tinyusb,ipbtstack=ipv4only' ;;
  *) board="$1" ;;
esac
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
