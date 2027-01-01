#pragma once
#define WIFI_SSID "YOUR_WIFI"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define PANDA_PASSWORD "CHANGE-THIS-BEFORE-USE"
#define PANDA_HOSTNAME "p5plug"
#define NTP_HOST "pool.ntp.org"
// For optional experimental direct Tuya 3.4 / 3.5 on ESP32 only:
#define PANDA_ENABLE_TUYA 0
// Optional remote PlayStation engine (Linux p5plug gateway, not Reactor directly).
#define PANDA_CONSOLE_GATEWAY ""
#define PANDA_CONSOLE_TOKEN ""
// USB HID defaults to enabled on ESP32-S2/S3 and Pico W/Pico 2 W.
// Uncomment to disable the local keyboard deliberately.
// #define PANDA_ENABLE_USB_HID 0
// Leave empty until the actual recovery key has been verified on the console.
#define PANDA_RECOVERY_KEY ""
// External 3.3 V logic VBUS detector GPIO for independently powered hardware.
// Set the actual board-specific pin before deploying; -1 is prototype-only.
// Never connect 5 V USB VBUS directly to a GPIO.
#define PANDA_USB_VBUS_SENSE_PIN -1
// Pico only: enable on first-time empty LittleFS setup, then disable and rebuild.
// This allows formatting when the filesystem cannot be mounted.
#define PANDA_INIT_LITTLEFS 0
