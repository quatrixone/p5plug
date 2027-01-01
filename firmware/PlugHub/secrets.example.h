#pragma once
#define WIFI_SSID "YOUR_WIFI"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define PANDA_PASSWORD "CHANGE-THIS-BEFORE-USE"
#define PANDA_HOSTNAME "p5plug"
#define NTP_HOST "pool.ntp.org"
// For optional experimental direct Tuya 3.4 / 3.5:
// Install LynkTuyaLocal Arduino library, then change 0 to 1:
#define PANDA_ENABLE_TUYA 0
// Optional remote PlayStation engine (Linux p5plug gateway, not Reactor directly).
#define PANDA_CONSOLE_GATEWAY "" // LAN IPv4:port, e.g. 192.168.1.50:8080
#define PANDA_CONSOLE_TOKEN "" // PANDA_PASSWORD of that Linux hub
// Optional standalone USB HID keyboard on ESP32-S2/S3. Select USB-OTG (TinyUSB) mode.
#define PANDA_ENABLE_USB_HID 0
// Leave empty until the actual recovery key has been verified on the console.
#define PANDA_RECOVERY_KEY ""
