#include "Panel.h"
#include "WifiConnection.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <atomic>

extern const uint8_t htmlStart[] asm("_binary_panel_html_start");
extern const uint8_t htmlEnd[] asm("_binary_panel_html_end");

namespace Panel {
namespace {
Settings cfg;
QueueHandle_t changes;
std::atomic<int> percent{-1};
std::atomic<uint32_t> restartAt{0};
std::atomic<int> alarmState{0};
std::atomic<int> command{AlarmClock::None};

esp_err_t reply(httpd_req_t* r,const char* status,const char* text) {
  httpd_resp_set_status(r,status);
  httpd_resp_set_type(r,"text/plain; charset=utf-8");
  return httpd_resp_sendstr(r,text);
}
esp_err_t home(httpd_req_t* r) {
  httpd_resp_set_type(r,"text/html; charset=utf-8");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
  return httpd_resp_send(r,(const char*)htmlStart,htmlEnd-htmlStart);
}
bool allowed(httpd_req_t* r) {
  char pin[5]{};
  static uint32_t lastFailure=0;
  if (lastFailure && millis()-lastFailure<1200) return false;
  if (httpd_req_get_hdr_value_str(r,"X-Clock-Key",pin,sizeof(pin))==ESP_OK &&
      strcmp(pin,WifiConnection::pin())==0 && !restartAt.load()) return true;
  lastFailure=millis();
  return false;
}
esp_err_t get(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","pin");
  JsonDocument doc;
  cfg.encode(doc);
  doc["timeReady"]=clockReady(time(nullptr));
  for (int i=0;i<cityCount;i++) {
    doc["cities"].add(cities[i].fa);
    doc["citiesEn"].add(cities[i].name);
  }
  String body;
  serializeJson(doc,body);
  httpd_resp_set_type(r,"application/json");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  return httpd_resp_sendstr(r,body.c_str());
}
esp_err_t networks(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","expired");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  // HTTP handlers run serially. Share the completed result across panel clients.
  static String results;
  if (r->method==HTTP_POST) {
    results="";
    if (WiFi.scanNetworks(true,false,false,200)==WIFI_SCAN_FAILED)
      return reply(r,"503 Service Unavailable","scanFailed");
    return reply(r,"202 Accepted","scanning");
  }
  if (!results.length()) {
    int count=WiFi.scanComplete();
    if (count==WIFI_SCAN_RUNNING) return reply(r,"202 Accepted","scanning");
    if (count<0) return reply(r,"503 Service Unavailable","scanFailed");
    JsonDocument doc;
    JsonArray list=doc.to<JsonArray>();
    for (int i=0;i<count && i<256 && list.size()<40;i++) {
      String name=WiFi.SSID(i);
      if (!name.length()) continue;
      bool secured=WiFi.encryptionType(i)!=WIFI_AUTH_OPEN;
      int signal=WiFi.RSSI(i);
      JsonObject item;
      for (JsonObject entry:list) {
        if (entry["name"]==name && entry["secured"]==secured) {
          item=entry;
          break;
        }
      }
      if (item.isNull()) {
        item=list.add<JsonObject>();
        item["name"]=name;
        item["secured"]=secured;
        item["signal"]=signal;
      } else if (signal>item["signal"].as<int>()) item["signal"]=signal;
    }
    WiFi.scanDelete();
    if (doc.overflowed()) return reply(r,"503 Service Unavailable","scanFailed");
    serializeJson(doc,results);
  }
  httpd_resp_set_type(r,"application/json");
  return httpd_resp_sendstr(r,results.c_str());
}

esp_err_t save(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","expired");
  char body[2049];
  if (!r->content_len || r->content_len>=sizeof(body)) return reply(r,"400 Bad Request","size");
  size_t n=0;
  while (n<r->content_len) {
    int got=httpd_req_recv(r,body+n,r->content_len-n);
    if (got<=0) return ESP_FAIL;
    n+=got;
  }
  JsonDocument doc;
  Settings next;
  if (deserializeJson(doc,body,n) || !next.decode(doc.as<JsonVariantConst>()))
    return reply(r,"400 Bad Request","invalid");
  if (doc["dns"].isNull()) memcpy(next.dns,cfg.dns,sizeof cfg.dns);
  bool dnsChanged=memcmp(cfg.dns,next.dns,sizeof cfg.dns)!=0;
  String network=doc["ssid"] | "";
  String key=doc["pass"] | "";
  if (network.length()>32 || key.length()>63 || (key.length() && (key.length()<8 || !network.length())))
    return reply(r,"400 Bad Request","credentials");
  JsonDocument clean;
  next.encode(clean);
  String json;
  serializeJson(clean,json);
  Preferences p;
  if (!p.begin("mc",false) || p.putString("cfg",json)!=json.length())
    return reply(r,"500 Internal Server Error","saveError");
  cfg=next;
  xQueueOverwrite(changes,&cfg);
  if (network.length() || dnsChanged) {
    if (network.length() && !WifiConnection::save(network,key)) return reply(r,"500 Internal Server Error","wifiError");
    restartAt=millis()+1500;
    return reply(r,"200 OK","restart");
  }
  return reply(r,"200 OK","saved");
}

esp_err_t phoneTime(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","expired");
  char stamp[11]{};
  if (httpd_req_get_hdr_value_str(r,"X-Clock-Time",stamp,sizeof stamp)!=ESP_OK ||
      strlen(stamp)!=10 || strspn(stamp,"0123456789")!=10)
    return reply(r,"400 Bad Request","invalid");
  unsigned long seconds=strtoul(stamp,nullptr,10);
  if (seconds<1704067200UL || seconds>2147483647UL)
    return reply(r,"400 Bad Request","invalid");
  if (clockReady(time(nullptr))) return reply(r,"200 OK","alreadySet");
  timeval tv{static_cast<time_t>(seconds),0};
  if (settimeofday(&tv,nullptr)!=0) return reply(r,"500 Internal Server Error","invalid");
  return reply(r,"200 OK","timeSet");
}

esp_err_t alarm(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","expired");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  int state=alarmState.load();
  if (r->method==HTTP_GET) {
    char seconds[8];
    snprintf(seconds,sizeof seconds,"%d",state>1?state-1:0);
    httpd_resp_set_hdr(r,"X-Snooze-Seconds",seconds);
    return reply(r,"200 OK",state==1?"ringing":state>1?"snoozed":"idle");
  }
  if (strcmp(r->uri,"/alarm/snooze")==0) {
    if (state!=1) return reply(r,"409 Conflict","inactive");
    command=AlarmClock::Snooze;
  } else {
    if (!state) return reply(r,"409 Conflict","inactive");
    command=AlarmClock::Stop;
  }
  return reply(r,"200 OK","ok");
}

esp_err_t update(httpd_req_t* r) {
  if (!allowed(r)) return reply(r,"403 Forbidden","badPin");
  auto part=esp_ota_get_next_update_partition(nullptr);
  if (!part || r->content_len<sizeof(esp_image_header_t) || r->content_len>part->size)
    return reply(r,"400 Bad Request","fileSize");
  esp_ota_handle_t handle;
  if (esp_ota_begin(part,r->content_len,&handle)!=ESP_OK)
    return reply(r,"500 Internal Server Error","flashError");
  percent=0;
  uint8_t buf[2048];
  size_t n=0;
  uint32_t started=millis();
  while (n<r->content_len) {
    int got=httpd_req_recv(r,(char*)buf,min(sizeof(buf),r->content_len-n));
    if (got<=0 || millis()-started>180000 || esp_ota_write(handle,buf,got)!=ESP_OK) {
      esp_ota_abort(handle);
      percent=-1;
      return reply(r,"400 Bad Request","transfer");
    }
    n+=got;
    percent=int(n*100/r->content_len);
  }
  esp_app_desc_t desc{};
  if (esp_ota_end(handle)!=ESP_OK || esp_ota_get_partition_description(part,&desc)!=ESP_OK ||
      strncmp(desc.project_name,esp_ota_get_app_description()->project_name,sizeof(desc.project_name))!=0 ||
      esp_ota_set_boot_partition(part)!=ESP_OK) {
    percent=-1;
    return reply(r,"400 Bad Request","image");
  }
  restartAt=millis()+1500;
  return reply(r,"200 OK","installed");
}
}

bool start(Settings& initial) {
  Preferences p;
  if (p.begin("mc",true)) {
    JsonDocument doc;
    Settings saved;
    if (!deserializeJson(doc,p.getString("cfg")) && saved.decode(doc.as<JsonVariantConst>())) {
      cfg=saved;
      cfg.upgradePages(doc.as<JsonVariantConst>());
    }
    p.end();
  }
  initial=cfg;
  changes=xQueueCreate(1,sizeof(Settings));
  httpd_handle_t server=nullptr;
  httpd_config_t options=HTTPD_DEFAULT_CONFIG();
  options.stack_size=9216;
  options.lru_purge_enable=true;
  options.max_open_sockets=4;
  options.max_uri_handlers=10;
  if (!changes || httpd_start(&server,&options)!=ESP_OK) return false;
  httpd_uri_t routes[]={{"/",HTTP_GET,home,nullptr},{"/config",HTTP_GET,get,nullptr},
                        {"/networks",HTTP_POST,networks,nullptr},{"/networks",HTTP_GET,networks,nullptr},
                        {"/time",HTTP_POST,phoneTime,nullptr},
                        {"/config",HTTP_POST,save,nullptr},{"/update",HTTP_POST,update,nullptr},
                        {"/alarm",HTTP_GET,alarm,nullptr},{"/alarm/stop",HTTP_POST,alarm,nullptr},
                        {"/alarm/snooze",HTTP_POST,alarm,nullptr}};
  for (auto& route:routes)
    if (httpd_register_uri_handler(server,&route)!=ESP_OK) return false;
  return true;
}
bool poll(Settings& settings) {
  uint32_t deadline=restartAt.load();
  if (deadline && int32_t(millis()-deadline)>=0) ESP.restart();
  return changes && xQueueReceive(changes,&settings,0)==pdTRUE;
}
int progress() { return percent.load(); }
AlarmClock::Action alarmAction() {
  return static_cast<AlarmClock::Action>(command.exchange(AlarmClock::None));
}
void setAlarmState(bool ringing,int remaining) {
  alarmState=ringing?1:remaining?remaining+1:0;
}
}
