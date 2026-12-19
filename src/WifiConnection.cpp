#include "WifiConnection.h"
#include <Preferences.h>
#include <WiFi.h>
#include <ArduinoJson.h>

namespace {
#if __has_include("WifiLocal.h")
#include "WifiLocal.h"
#else
const char* ssid="";
const char* password="";
#endif
char code[5];
bool ap=false;
bool joined=false;
uint32_t started;
}

namespace WifiConnection {
#if __has_include("SetupLocal.h")
#include "SetupLocal.h"
#endif
char setupPassword[64]{};
void begin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
#ifdef LOCAL_SETUP_PASSWORD
  static_assert(sizeof(LOCAL_SETUP_PASSWORD)>=9 && sizeof(LOCAL_SETUP_PASSWORD)<=64,"Invalid setup key length");
  strcpy(setupPassword,LOCAL_SETUP_PASSWORD);
#else
  snprintf(setupPassword,sizeof setupPassword,"%08lX%04lX",(unsigned long)esp_random(),(unsigned long)(esp_random()&0xffff));
#endif
  snprintf(code,sizeof(code),"%04lu",(unsigned long)(esp_random()%10000));
  Preferences pref;
  JsonDocument doc;
  if (pref.begin("mc-wifi",true)) {
    deserializeJson(doc,pref.getString("net"));
    pref.end();
  }
  String name=doc["ssid"] | ssid;
  String key=doc["pass"] | password;
  WiFi.setAutoReconnect(true);
  if (name.length()) WiFi.begin(name.c_str(),key.c_str());
  started=millis()-(name.length()?0:20000);
}
bool save(const String& network,const String& key) {
  JsonDocument doc;
  doc["ssid"]=network;
  doc["pass"]=key;
  String json;
  serializeJson(doc,json);
  Preferences pref;
  return pref.begin("mc-wifi",false) && pref.putString("net",json)==json.length();
}
bool connected() { return WiFi.status()==WL_CONNECTED; }
const char* pin() { return code; }
bool setupMode() { return ap; }
String address() {
  if (ap) return WiFi.softAPIP().toString();
  return connected()?WiFi.localIP().toString():"Connecting...";
}
void tick() {
  if (connected()) {
    joined=true;
    started=millis();
    if (ap) {
      WiFi.softAPdisconnect(true);
      ap=false;
    }
  } else if (millis()-started>=20000) {
    started=millis();
    if (!joined && !ap) {
      WiFi.mode(WIFI_AP_STA);
      ap=WiFi.softAP("MultiClock-Setup",setupPassword);
    }
    if (!ap || !WiFi.softAPgetStationNum()) WiFi.reconnect();
  }
}
}
