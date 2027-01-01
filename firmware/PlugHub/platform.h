#pragma once
// Shared MCU platform adapters. Wi-Fi and USB device mode are the base profile.
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "secrets.h"

#if defined(ARDUINO_ARCH_RP2040)
#define P5_PICO 1
#include <LittleFS.h>
#else
#define P5_PICO 0
#include <Preferences.h>
#include <esp_system.h>
#endif

#ifndef PANDA_ENABLE_TUYA
#define PANDA_ENABLE_TUYA 0
#endif
#if P5_PICO && PANDA_ENABLE_TUYA
#error "The existing direct Tuya library is ESP32-only; use supported LAN HTTP plugs or an optional bridge on Pico."
#endif

#ifndef PANDA_ENABLE_USB_HID
#if P5_PICO || defined(CONFIG_IDF_TARGET_ESP32S2) || defined(CONFIG_IDF_TARGET_ESP32S3)
#define PANDA_ENABLE_USB_HID 1
#else
#define PANDA_ENABLE_USB_HID 0
#endif
#endif
#ifndef PANDA_RECOVERY_KEY
#define PANDA_RECOVERY_KEY ""
#endif
// Optional board-specific, safe 3.3 V logic sensing of console USB VBUS.
// Never connect the console's 5 V VBUS directly to a GPIO.
#ifndef PANDA_USB_VBUS_SENSE_PIN
#define PANDA_USB_VBUS_SENSE_PIN -1
#endif

#if P5_PICO
#ifndef PANDA_INIT_LITTLEFS
#define PANDA_INIT_LITTLEFS 0
#endif
inline bool storageBegin(){
  LittleFSConfig config;
  config.setAutoFormat(false);
  LittleFS.setConfig(config);
  if(LittleFS.begin())return true;
#if PANDA_INIT_LITTLEFS
  // Only for deliberate first-time provisioning. Disable after initial setup.
  return LittleFS.format() && LittleFS.begin();
#else
  return false;
#endif
}
inline bool storageSave(const String& data){
  File f=LittleFS.open("/devices.tmp","w");
  if(!f)return false;
  size_t written=f.print(data);
  f.close();
  if(written!=data.length()){
    LittleFS.remove("/devices.tmp");
    return false;
  }
  // LittleFS rename atomically replaces an existing regular file.
  if(!LittleFS.rename("/devices.tmp","/devices.json")){
    LittleFS.remove("/devices.tmp");
    return false;
  }
  return true;
}
inline bool storageLoad(String& out){
  if(!LittleFS.exists("/devices.json")){out="[]";return true;}
  File f=LittleFS.open("/devices.json","r");
  if(!f || f.size()>32768)return false;
  size_t expected=f.size();
  out=f.readString();
  f.close();
  return out.length()==expected;
}
inline uint32_t randomWord(){return rp2040.hwrand32();}
inline const char* platformName(){return "Pico W / Pico 2 W";}
inline void wifiStart(){
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(PANDA_HOSTNAME);
  WiFi.setTimeout(8000);
  WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
}
inline void wifiMaintain(){
  static uint32_t last=millis();
  if(WiFi.status()!=WL_CONNECTED && uint32_t(millis()-last)>=15000){
    last=millis();
    WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
  }
}
#else
static Preferences prefs;
inline bool storageBegin(){return prefs.begin("pandahub",false);}
inline bool storageSave(const String& data){return prefs.putBytes("devices",data.c_str(),data.length())==data.length();}
inline bool storageLoad(String& out){
  size_t n=prefs.getBytesLength("devices");
  if(!n){out="[]";return true;}
  if(n>32768)return false;
  char* buf=(char*)malloc(n+1);
  if(!buf)return false;
  size_t got=prefs.getBytes("devices",buf,n);
  buf[n]='\0';
  if(got==n)out=buf;
  free(buf);
  return got==n&&out.length()==n;
}
inline uint32_t randomWord(){return esp_random();}
inline const char* platformName(){return "ESP32";}
inline void wifiStart(){
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(PANDA_HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
}
inline void wifiMaintain(){}
#endif

inline bool platformHttpBegin(HTTPClient& http,WiFiClient& client,const String& url){
#if P5_PICO
  // Arduino-Pico owns the HTTP transport and does not expose setConnectTimeout.
  (void)client;
  return http.begin(url);
#else
  if(!http.begin(client,url))return false;
  http.setConnectTimeout(2500);
  return true;
#endif
}

#if PANDA_ENABLE_USB_HID
#if P5_PICO
#ifndef USE_TINYUSB
#error "Select Adafruit TinyUSB (device) USB stack for Pico W / Pico 2 W."
#endif
#include <Adafruit_TinyUSB.h>
static const uint8_t keyboardDescriptor[]={TUD_HID_REPORT_DESC_KEYBOARD()};
static Adafruit_USBD_HID recoveryKeyboard;
#else
#if !defined(CONFIG_TINYUSB_HID_ENABLED) || (defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE)
#error "Select an OTG-capable ESP32 and USB-OTG (TinyUSB) mode for the USB HID keyboard."
#endif
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "tusb.h"
static USBHIDKeyboard recoveryKeyboard;
#endif
static bool hidStarted=false;
static bool hidVbus=false;

inline bool usbVbusPresent(){
#if PANDA_USB_VBUS_SENSE_PIN >= 0
  return digitalRead(PANDA_USB_VBUS_SENSE_PIN)==HIGH;
#else
  // Prototype fallback: USB enumeration only; not a VBUS-monitoring circuit.
  return true;
#endif
}
inline void hidMaintain(){
  if(!hidStarted)return;
#if P5_PICO && defined(TINYUSB_NEED_POLLING_TASK)
  TinyUSBDevice.task();
#endif
#if PANDA_USB_VBUS_SENSE_PIN >= 0
  bool present=usbVbusPresent();
  if(present!=hidVbus){
    hidVbus=present;
    // Keep Wi-Fi and plug services running while the console USB port is off.
    if(present)tud_connect();
    else tud_disconnect();
  }
#endif
}
inline bool hidBegin(){
#if PANDA_USB_VBUS_SENSE_PIN >= 0
  pinMode(PANDA_USB_VBUS_SENSE_PIN,INPUT);
#endif
#if P5_PICO
  if(!TinyUSBDevice.isInitialized())TinyUSBDevice.begin(0);
  recoveryKeyboard.setBootProtocol(HID_ITF_PROTOCOL_KEYBOARD);
  recoveryKeyboard.setPollInterval(2);
  recoveryKeyboard.setReportDescriptor(keyboardDescriptor,sizeof(keyboardDescriptor));
  recoveryKeyboard.setStringDescriptor("p5plug keyboard");
  if(!recoveryKeyboard.begin())return false;
#if PANDA_USB_VBUS_SENSE_PIN >= 0
  TinyUSBDevice.setConfigurationAttribute(0xC0); // Self-powered, no remote wake.
  TinyUSBDevice.setConfigurationMaxPower(0);
#endif
  // Apply the completed descriptors even if the host enumerated earlier.
  TinyUSBDevice.detach();
  delay(10);
  if(usbVbusPresent())TinyUSBDevice.attach();
#else
#if PANDA_USB_VBUS_SENSE_PIN >= 0
  USB.usbAttributes(0xC0); // Self-powered, no remote wake.
  USB.usbPower(0);
#endif
  recoveryKeyboard.begin();
  if(!USB.begin())return false;
  if(!usbVbusPresent())tud_disconnect();
#endif
  hidVbus=usbVbusPresent();
  hidStarted=true;
  return true;
}
inline bool hidMounted(){
  hidMaintain();
  return hidStarted && usbVbusPresent() && tud_mounted() && !tud_suspended();
}
inline bool hidReport(uint8_t key){
  if(!hidMounted())return false;
#if P5_PICO
  uint32_t start=millis();
  while(!recoveryKeyboard.ready()){
    if(!hidMounted() || uint32_t(millis()-start)>250)return false;
    delay(1);
  }
  uint8_t keys[6]={key,0,0,0,0,0};
  return recoveryKeyboard.keyboardReport(0,0,keys);
#else
  if(key)return recoveryKeyboard.pressRaw(key)>0;
  recoveryKeyboard.releaseAll();
  // Arduino ESP32 releaseAll() does not expose transfer confirmation.
  return true;
#endif
}
#endif
