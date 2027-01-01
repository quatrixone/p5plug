#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <time.h>
#include "secrets.h"
#include "web_assets.h"
#ifndef PANDA_CONSOLE_GATEWAY
#define PANDA_CONSOLE_GATEWAY ""
#endif
#ifndef PANDA_CONSOLE_TOKEN
#define PANDA_CONSOLE_TOKEN ""
#endif
#ifndef PANDA_ENABLE_USB_HID
#define PANDA_ENABLE_USB_HID 0
#endif
#ifndef PANDA_RECOVERY_KEY
#define PANDA_RECOVERY_KEY ""
#endif
#if PANDA_ENABLE_USB_HID
#if !defined(CONFIG_TINYUSB_HID_ENABLED) || (defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE)
#error "Select an OTG-capable ESP32 and USB-OTG (TinyUSB) mode for the USB HID keyboard."
#endif
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "tusb.h"
USBHIDKeyboard recoveryKeyboard;
String hidLast="idle";
#endif
#if PANDA_ENABLE_TUYA
#include <LynkTuya.h>
#endif

WebServer server(80);
Preferences prefs;
JsonDocument db;
const size_t MAX_DEVICES=12;
const char* providers[]={"demo","shelly1","shelly2","tasmota","home_assistant","homey","bridge"
#if PANDA_ENABLE_TUYA
,"tuya"
#endif
};
const char* requestHeaders[]={"Authorization","X-Panda-Request","Content-Type"};
String errorText;

void jsonReply(int code, JsonVariantConst value) {
  String out;
  serializeJson(value,out);
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Content-Type-Options","nosniff");
  server.send(code,"application/json; charset=utf-8",out);
}
void replyError(int code, const String& msg, bool offline=false) {
  JsonDocument out; out["error"]=msg;
  if(offline){out["online"]=false;out["on"]=nullptr;}
  jsonReply(code,out.as<JsonVariantConst>());
}
bool auth() {
  const String bearer="Bearer "+String(PANDA_PASSWORD);
  if(server.authenticate("admin",PANDA_PASSWORD) || server.header("Authorization")==bearer)return true;
  server.requestAuthentication(BASIC_AUTH,"p5plug");return false;
}
bool writeAuth() {
  if(server.header("X-Panda-Request")!="1"){replyError(403,"Chýba X-Panda-Request.");return false;}
  return true;
}
bool readBody(JsonDocument& doc) {
  if(server.header("Content-Type").indexOf("application/json")!=0){replyError(400,"Očakávam application/json.");return false;}
  String raw=server.arg("plain");
  if(raw.length()==0||raw.length()>8192||deserializeJson(doc,raw)||!doc.is<JsonObject>()){replyError(400,"Neplatný JSON.");return false;}
  return true;
}
bool supported(String p) {
  for(const char* x:providers)if(p==x)return true;return false;
}
bool safeId(String s) {
  if(!s.length()||s.length()>128)return false;
  for(size_t i=0;i<s.length();i++){char c=s[i];if(!isalnum((unsigned char)c)&&c!='_'&&c!='-'&&c!='.')return false;}return true;
}
bool validHost(String host, bool tuya=false) {
  int split=host.indexOf(':');String ipStr=split<0?host:host.substring(0,split);
  IPAddress ip;if(!ip.fromString(ipStr))return false;
  if(split>=0){if(tuya)return false;String port=host.substring(split+1);if(port.length()==0||port.length()>5)return false;
    for(size_t i=0;i<port.length();i++)if(!isdigit((unsigned char)port[i]))return false;
    if(port.toInt()<1||port.toInt()>65535)return false;
  }
  return ip[0]==10 || (ip[0]==172&&ip[1]>=16&&ip[1]<=31) || (ip[0]==192&&ip[1]==168) ||
         (ip[0]==100&&ip[1]>=64&&ip[1]<=127);
}
String randomId() {
  char buf[33];snprintf(buf,sizeof(buf),"%08lx%08lx%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());return String(buf);
}
bool saveDb() {
  String s;serializeJson(db,s);return prefs.putBytes("devices",s.c_str(),s.length())==s.length();
}
void loadDb() {
  db.to<JsonArray>();size_t n=prefs.getBytesLength("devices");
  if(!n||n>32768)return;
  char* buf=(char*)malloc(n+1);if(!buf)return;
  size_t got=prefs.getBytes("devices",buf,n);buf[n]='\0';
  if(got!=n||deserializeJson(db,buf,n)||!db.is<JsonArray>())db.to<JsonArray>();
  free(buf);
}
void publicDevice(JsonObjectConst d, JsonObject out) {
  const char* keys[]={"id","name","room","provider","host","channel"};
  for(const char* key:keys)if(!d[key].isNull())out[key].set(d[key]);
}
bool copyString(JsonObjectConst src,JsonObject out,const char* key,size_t maxLen,bool required=false) {
  JsonVariantConst v=src[key];
  if(v.isNull()&&!required){out[key]="";return true;}
  if(!v.is<const char*>())return false;
  String s=v.as<String>();if(s.length()>maxLen||(required&&s.length()==0))return false;
  out[key]=s;return true;
}
bool normalize(JsonObjectConst src,JsonObject out) {
  String p=src["provider"]|"";
  if(!supported(p)){errorText="Nepodporovaný konektor.";return false;}
  if(!copyString(src,out,"name",64,true)||!copyString(src,out,"room",64)){errorText="Neplatný názov alebo miestnosť.";return false;}
  out["provider"]=p;out["id"]=randomId();
  if(p=="demo"){out["demo_on"]=false;return true;}
  if(!copyString(src,out,"host",64,true)||!validHost(out["host"].as<String>(),p=="tuya")){
    errorText="Zadaj lokálnu IPv4 adresu (prípadne :port, Tuya bez portu).";return false;
  }
  if(p=="shelly1"||p=="shelly2"||p=="tasmota"||p=="tuya"){
    int min=(p=="tasmota"||p=="tuya")?1:0,max=p=="tuya"?255:31;
    if(!src["channel"].is<int>()||src["channel"].is<bool>()||src["channel"].as<int>()<min||src["channel"].as<int>()>max){errorText="Neplatný kanál.";return false;}
    out["channel"]=src["channel"];
  }
  if(p=="shelly1"||p=="shelly2"||p=="tasmota"){
    if(!copyString(src,out,"username",64)||!copyString(src,out,"password",128)){errorText="Neplatné prihlasovacie údaje.";return false;}
  }
  if(p=="tuya"||p=="home_assistant"||p=="homey"||p=="bridge"){
    if(!copyString(src,out,"device_id",128,true)||!safeId(out["device_id"].as<String>())){errorText="Neplatné ID zariadenia.";return false;}
  }
  if(p=="home_assistant"&&!out["device_id"].as<String>().startsWith("switch.")){errorText="Použi entitu switch.nazov.";return false;}
  if(p=="tuya"){
    if(!copyString(src,out,"local_key",16,true)||out["local_key"].as<String>().length()!=16||!copyString(src,out,"version",3,true)){errorText="Neplatný Local Key alebo verzia.";return false;}
    String v=out["version"].as<String>();if(v!="3.4"&&v!="3.5"){errorText="ESP32 priamo podporuje iba experimentálne Tuya 3.4/3.5.";return false;}
  }
  if(p=="home_assistant"||p=="homey"||p=="bridge"){
    if(!copyString(src,out,"token",512,true)){errorText="Chýba API token.";return false;}
  }
  return true;
}
String encode(String s) {
  String out;const char* hex="0123456789ABCDEF";
  for(size_t i=0;i<s.length();i++){unsigned char c=s[i];if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=(char)c;
    else {out+='%';out+=hex[c>>4];out+=hex[c&15];}}
  return out;
}
bool httpJson(JsonObjectConst d,const String& path,JsonDocument& result,const char* method="GET",const String& payload="",const String& authType="") {
  WiFiClient client;HTTPClient http;
  String url="http://"+d["host"].as<String>()+path;
  if(!http.begin(client,url)){errorText="Nedostupná adresa.";return false;}
  http.setConnectTimeout(2500);http.setTimeout(authType=="bridge"?12000:4000);http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(authType=="basic" && d["username"].as<String>().length() && d["password"].as<String>().length())
    http.setAuthorization(d["username"].as<const char*>(),d["password"].as<const char*>());
  if(authType=="bearer"||authType=="bridge")http.addHeader("Authorization","Bearer "+d["token"].as<String>());
  if(authType=="bridge")http.addHeader("X-Panda-Request","1");
  if(String(method)!="GET")http.addHeader("Content-Type","application/json");
  int status=String(method)=="GET"?http.GET():http.sendRequest(method,payload);
  if(status<200||status>=300){errorText=status>0?"Zariadenie vrátilo HTTP "+String(status):"Zariadenie je nedostupné.";http.end();return false;}
  int length=http.getSize();
  if(length>24576){http.end();errorText="Príliš veľká odpoveď.";return false;}
  String raw=http.getString();http.end();
  if(raw.length()>24576){errorText="Príliš veľká odpoveď.";return false;}
  result.clear();
  if(raw.length()&&deserializeJson(result,raw)){errorText="Neplatná JSON odpoveď.";return false;}
  return true;
}
bool boolState(JsonVariantConst v,JsonDocument& result,JsonVariantConst watts=JsonVariantConst()) {
  if(!v.is<bool>()){errorText="Zariadenie nevrátilo potvrdený ON/OFF stav.";return false;}
  result.clear();result["online"]=true;result["on"]=v.as<bool>();
  if(watts.is<float>()||watts.is<long>())result["watts"]=watts.as<float>();
  return true;
}
bool stringState(String s,JsonDocument& result) {
  s.toLowerCase();if(s!="on"&&s!="off"){errorText="Neznámy stav ON/OFF.";return false;}
  result.clear();result["online"]=true;result["on"]=(s=="on");return true;
}
#if PANDA_ENABLE_TUYA
template<TuyaProtocolVersion V> bool localTuya(JsonObjectConst d,int desired,JsonDocument& result){
  IPAddress ip;if(!ip.fromString(d["host"].as<const char*>()))return false;
  String key=d["local_key"].as<String>(),dp=String(d["channel"].as<int>());
  LynkTuyaDevice<V> plug(ip,key.c_str());plug.setTimeout(3000);
  if(desired>=0){
    time_t now=time(nullptr);
    if(now<1700000000){errorText="Tuya potrebuje synchronizovaný čas (NTP).";return false;}
    if(!plug.turn((uint32_t)now,desired==1,true,dp.c_str())){errorText="Tuya odmietla príkaz.";return false;}
  }
  bool on=false;if(!plug.getRelayState(on,dp.c_str(),true)){errorText="Tuya nevrátila stav.";return false;}
  result["online"]=true;result["on"]=on;return true;
}
#endif
bool control(JsonObject d,int desired,JsonDocument& result){
  String p=d["provider"].as<String>(), id=d["device_id"]|"";
  int ch=d["channel"]|0; JsonDocument response;
  if(p=="demo"){
    bool old=d["demo_on"]|false;
    if(desired>=0){d["demo_on"]=(desired==1);if(!saveDb()){d["demo_on"]=old;errorText="Nedá sa uložiť stav.";return false;}}
    result["online"]=true;result["on"]=d["demo_on"].as<bool>();return true;
  }
  if(p=="shelly1"){
    String base="/relay/"+String(ch);
    if(desired>=0&&!httpJson(d,base+"?turn="+(desired?"on":"off"),response,"GET","","basic"))return false;
    if(!httpJson(d,base,response,"GET","","basic"))return false;
    return boolState(response["ison"],result);
  }
  if(p=="shelly2"){
    String param=String(ch);
    if(desired>=0&&!httpJson(d,"/rpc/Switch.Set?id="+param+"&on="+(desired?"true":"false"),response,"GET","","basic"))return false;
    if(!httpJson(d,"/rpc/Switch.GetStatus?id="+param,response,"GET","","basic"))return false;
    return boolState(response["output"],result,response["apower"]);
  }
  if(p=="tasmota"){
    String cmd="Power"+String(ch);String path="/cm?cmnd="+encode(cmd+(desired<0?"":(desired?" ON":" OFF")));
    String pass=d["password"]|"",user=d["username"]|"";
    if(pass.length())path+="&user="+encode(user.length()?user:"admin")+"&password="+encode(pass);
    if(!httpJson(d,path,response))return false;
    String prop="POWER"+String(ch),v=response[prop]|"";
    if(!v.length()&&ch==1)v=response["POWER"]|"";
    return stringState(v,result);
  }
  if(p=="home_assistant"){
    if(desired>=0){String body="{\"entity_id\":\""+id+"\"}";
      if(!httpJson(d,"/api/services/switch/turn_"+String(desired?"on":"off"),response,"POST",body,"bearer"))return false;
    }
    if(!httpJson(d,"/api/states/"+id,response,"GET","","bearer"))return false;
    return stringState(response["state"]|"",result);
  }
  if(p=="homey"){
    String base="/api/manager/devices/device/"+id;
    if(desired>=0&&!httpJson(d,base+"/capability/onoff",response,"PUT",desired?"{\"value\":true}":"{\"value\":false}","bearer"))return false;
    if(!httpJson(d,base,response,"GET","","bearer"))return false;
    return boolState(response["capabilitiesObj"]["onoff"]["value"],result,response["capabilitiesObj"]["measure_power"]["value"]);
  }
  if(p=="bridge"){
    String base="/api/devices/"+id+"/state";
    if(!httpJson(d,base,response,desired<0?"GET":"POST",desired==1?"{\"on\":true}":"{\"on\":false}","bridge"))return false;
    if(!(response["online"]|false)){errorText="Vzdialená zásuvka je nedostupná.";return false;}
    return boolState(response["on"],result,response["watts"]);
  }
#if PANDA_ENABLE_TUYA
  if(p=="tuya")return d["version"]=="3.4"?localTuya<TUYA_V34>(d,desired,result):localTuya<TUYA_V35>(d,desired,result);
#endif
  errorText="Nepodporovaný konektor.";return false;
}
void serveAsset(const char* mime,const char* data) {
  if(!auth())return;
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("Content-Security-Policy","default-src 'self'; style-src 'self'; script-src 'self'; connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'");
  server.send_P(200,mime,data);
}
void info(){
  if(!auth())return;
  JsonDocument out;out["name"]="p5plug";out["platform"]="ESP32";out["limit"]=MAX_DEVICES;
  JsonArray a=out["providers"].to<JsonArray>();for(const char* p:providers)a.add(p);
  jsonReply(200,out.as<JsonVariantConst>());
}
bool consoleGateway(JsonDocument& config){
  String host=PANDA_CONSOLE_GATEWAY,token=PANDA_CONSOLE_TOKEN;
  if(!host.length()||!token.length()||!validHost(host))return false;
  config["host"]=host;config["token"]=token;return true;
}
#if PANDA_ENABLE_USB_HID
uint8_t keyUsage(const String& key){
  const char* names[]={"enter","escape","space","tab","backspace","right","left","down","up"};
  const uint8_t codes[]={0x28,0x29,0x2c,0x2b,0x2a,0x4f,0x50,0x51,0x52};
  for(size_t i=0;i<sizeof(codes);i++)if(key==names[i])return codes[i];
  for(int i=1;i<=12;i++)if(key=="f"+String(i))return 0x39+i;
  return 0;
}
void hidStatus(JsonDocument& out){
  JsonObject hid=out["hid"].to<JsonObject>();
  hid["enabled"]=true;hid["available"]=tud_mounted();hid["busy"]=false;
  hid["last"]=hidLast;
  if(keyUsage(PANDA_RECOVERY_KEY))hid["recovery_key"]=PANDA_RECOVERY_KEY;
}
void localHidAction(const String& action, JsonVariantConst steps){
  JsonDocument recovery;
  if(action=="recovery_key"){
    if(!keyUsage(PANDA_RECOVERY_KEY)){replyError(503,"Najprv nastav PANDA_RECOVERY_KEY.");return;}
    JsonObject step=recovery.to<JsonArray>().add<JsonObject>();
    step["key"]=PANDA_RECOVERY_KEY;
    steps=recovery.as<JsonVariantConst>();
  }
  JsonArrayConst array=steps.as<JsonArrayConst>();
  if(array.isNull()||array.size()<1||array.size()>16){replyError(400,"Očakávam 1–16 krokov makra.");return;}
  struct Step{uint8_t key;uint16_t ms;};
  Step plan[16];size_t index=0;uint32_t total=0;bool hasKey=false;
  for(JsonVariantConst v:array){
    JsonObjectConst step=v.as<JsonObjectConst>();
    if(step.isNull()){replyError(400,"Neplatný krok makra.");return;}
    if(step.size()==1&&step["wait_ms"].is<int>()){
      int ms=step["wait_ms"].as<int>();
      if(ms<1||ms>2000){replyError(400,"Neplatná dĺžka čakania.");return;}
      plan[index++]={0,(uint16_t)ms};total+=ms;
    }else if(step["key"].is<const char*>()&&(step.size()==1||(step.size()==2&&step["hold_ms"].is<int>()))){
      uint8_t key=keyUsage(step["key"].as<String>());
      int ms=step["hold_ms"]|100;
      if(!key||ms<50||ms>500){replyError(400,"Neplatný kláves alebo dĺžka stlačenia.");return;}
      plan[index++]={key,(uint16_t)ms};total+=ms;hasKey=true;
    }else{replyError(400,"Neplatný krok makra.");return;}
  }
  if(!hasKey||total>5000){replyError(400,"Makro musí obsahovať kláves a trvať najviac 5 sekúnd.");return;}
  if(!tud_mounted()){replyError(503,"USB klávesnica nie je pripojená k hostiteľovi.");return;}
  recoveryKeyboard.releaseAll();
  for(size_t i=0;i<index;i++){
    if(!tud_mounted()){recoveryKeyboard.releaseAll();hidLast="error";replyError(502,"USB klávesnica odpojená.");return;}
    if(plan[i].key&&!recoveryKeyboard.pressRaw(plan[i].key)){
      recoveryKeyboard.releaseAll();hidLast="error";replyError(502,"HID kláves nebolo možné odoslať.");return;
    }
    delay(plan[i].ms);
    if(plan[i].key)recoveryKeyboard.releaseAll();
  }
  if(!tud_mounted()){hidLast="error";replyError(502,"USB klávesnica odpojená.");return;}
  // A local report attempt does not prove that the PS5 accepted the key.
  hidLast="reports_attempted";
  JsonDocument out;out["requested"]=action;out["accepted"]=true;out["reports_attempted"]=true;out["console_confirmed"]=false;
  jsonReply(202,out.as<JsonVariantConst>());
}
#endif
void consoleStatus(){
  if(!auth())return;
  JsonDocument config,out;
  if(!consoleGateway(config)){
    out["enabled"]=false;out["available"]=false;out["bt_waker"]=false;
  }else if(!httpJson(config.as<JsonObjectConst>(),"/api/console",out,"GET","","bridge")){
    out.clear();out["enabled"]=true;out["available"]=false;out["error"]="p5plug Reactor gateway nedostupný.";
  }
#if PANDA_ENABLE_USB_HID
  hidStatus(out);
#endif
  jsonReply(200,out.as<JsonVariantConst>());
}
void consoleAction(){
  if(!auth()||!writeAuth())return;
  JsonDocument config,body,out;
  if(!readBody(body))return;
  String action=body["action"]|"";
  if(action!="wake"&&action!="rest"&&action!="restart"&&action!="auto_on"&&action!="auto_off"&&action!="stop_pass"&&action!="bt_wake"&&action!="recovery_key"&&action!="hid_macro"){
    replyError(400,"Nepodporovaná konzolová akcia.");return;
  }
#if PANDA_ENABLE_USB_HID
  if(action=="recovery_key"||action=="hid_macro"){localHidAction(action,body["steps"]);return;}
#endif
  if(!consoleGateway(config)){replyError(503,"Nastav PANDA_CONSOLE_GATEWAY a PANDA_CONSOLE_TOKEN.");return;}
  JsonDocument request;request["action"]=action;
  if(action=="hid_macro")request["steps"].set(body["steps"]);
  String payload;serializeJson(request,payload);
  if(!httpJson(config.as<JsonObjectConst>(),"/api/console/action",out,"POST",payload,"bridge")){replyError(502,errorText);return;}
  jsonReply(202,out.as<JsonVariantConst>());
}
void listDevices(){
  if(!auth())return;
  JsonDocument out;JsonArray a=out.to<JsonArray>();for(JsonObjectConst d:db.as<JsonArray>())publicDevice(d,a.add<JsonObject>());
  jsonReply(200,out.as<JsonVariantConst>());
}
void addDevice(){
  if(!auth()||!writeAuth())return;
  if(db.size()>=MAX_DEVICES){replyError(400,"Dosiahnutý limit 12 zariadení.");return;}
  JsonDocument data,checked;
  if(!readBody(data))return;
  if(!normalize(data.as<JsonObjectConst>(),checked.to<JsonObject>())){replyError(400,errorText);return;}
  JsonArray a=db.as<JsonArray>();a.add(checked.as<JsonObjectConst>());
  if(!saveDb()){a.remove(a.size()-1);replyError(500,"Nedá sa uložiť konfigurácia.");return;}
  JsonDocument out;publicDevice(checked.as<JsonObjectConst>(),out.to<JsonObject>());jsonReply(201,out.as<JsonVariantConst>());
}
void other(){
  if(!auth())return;
  String uri=server.uri(),base="/api/devices/";
  if(!uri.startsWith(base)){replyError(404,"Neznáme API.");return;}
  bool isState=uri.endsWith("/state");
  String id=uri.substring(base.length(),isState?uri.length()-6:uri.length());if(id.length()!=32){replyError(404,"Neplatné ID.");return;}
  JsonArray a=db.as<JsonArray>();size_t i=0;for(;i<a.size();i++)if(a[i]["id"].as<String>()==id)break;
  if(i==a.size()){replyError(404,"Zariadenie neexistuje.");return;}
  if(!isState&&server.method()==HTTP_DELETE){
    if(!writeAuth())return;
    JsonDocument backup;backup.set(db);a.remove(i);
    if(!saveDb()){db.set(backup);replyError(500,"Nedá sa uložiť konfigurácia.");return;}
    JsonDocument ok;ok["ok"]=true;jsonReply(200,ok.as<JsonVariantConst>());return;
  }
  if(isState&&(server.method()==HTTP_GET||server.method()==HTTP_POST)){
    int desired=-1;
    if(server.method()==HTTP_POST){
      JsonDocument body;if(!writeAuth()||!readBody(body))return;
      if(!body["on"].is<bool>()){replyError(400,"Pole on musí byť boolean.");return;}
      desired=body["on"].as<bool>()?1:0;
    }
    JsonDocument out;errorText="Chyba komunikácie.";
    if(!control(a[i].as<JsonObject>(),desired,out)){replyError(502,errorText,true);return;}
    if(desired>=0&&out["on"].as<bool>()!=(desired==1)){out["error"]="Zásuvka nepotvrdila požadovaný stav.";jsonReply(409,out.as<JsonVariantConst>());return;}
    jsonReply(200,out.as<JsonVariantConst>());return;
  }
  replyError(404,"Neznáme API.");
}
void setup(){
  Serial.begin(115200);
  String pwd=PANDA_PASSWORD;
  if(pwd.length()<12||pwd=="CHANGE-THIS-BEFORE-USE"){Serial.println("Nastav vlastné heslo v secrets.h.");return;}
  for(size_t i=0;i<pwd.length();i++)if(pwd[i]<33||pwd[i]>126){Serial.println("Heslo musí byť ASCII bez medzier.");return;}
  if(!prefs.begin("pandahub",false)){Serial.println("NVS sa nedá otvoriť.");return;}
  loadDb();
#if PANDA_ENABLE_USB_HID
  recoveryKeyboard.begin();
  USB.begin();
#endif
  WiFi.mode(WIFI_STA);WiFi.setHostname(PANDA_HOSTNAME);WiFi.setAutoReconnect(true);WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
  Serial.print("Pripájanie na Wi-Fi");
  while(WiFi.status()!=WL_CONNECTED){delay(500);Serial.print(".");}
  Serial.println();Serial.print("Hub: http://");Serial.println(WiFi.localIP());
  configTime(0,0,NTP_HOST);
  server.collectHeaders(requestHeaders,3);
  server.on("/",HTTP_GET,[]{serveAsset("text/html; charset=utf-8",ASSET_HTML);});
  server.on("/style.css",HTTP_GET,[]{serveAsset("text/css; charset=utf-8",ASSET_CSS);});
  server.on("/app.js",HTTP_GET,[]{serveAsset("text/javascript; charset=utf-8",ASSET_JS);});
  server.on("/api/info",HTTP_GET,info);
  server.on("/api/console",HTTP_GET,consoleStatus);
  server.on("/api/console/action",HTTP_POST,consoleAction);
  server.on("/api/devices",HTTP_GET,listDevices);
  server.on("/api/devices",HTTP_POST,addDevice);
  server.onNotFound(other);
  server.begin();
}
void loop(){server.handleClient();delay(2);}
