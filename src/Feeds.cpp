#include "Feeds.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <WiFi.h>


extern const uint8_t roots[] asm("_binary_roots_bin_start");

extern const uint8_t placesStart[] asm("_binary_places_bin_start");
extern const uint8_t placesEnd[] asm("_binary_places_bin_end");

namespace Feeds {
namespace {
QueueHandle_t configQueue, dataQueue;

bool request(const String& url,JsonDocument& filter,JsonDocument& json) {
  WiFiClientSecure tls;
  tls.setCACertBundle(roots);
  tls.setHandshakeTimeout(10);
  HTTPClient http;
  http.useHTTP10(true);
  http.setConnectTimeout(6000);
  http.setTimeout(8000);
  if (!http.begin(tls,url)) return false;
  int status=http.GET();
  bool ok=status==200 && http.getSize()<65536 &&
    !deserializeJson(json,http.getStream(),DeserializationOption::Filter(filter));
  if (!ok) Serial.printf("Feed request failed (%d)\n",status);
  http.end();
  return ok;
}

String weatherUrl(const Settings& cfg) {
  return "https://api.open-meteo.com/v1/forecast?latitude="+String(cfg.latitude,5)
    +"&longitude="+String(cfg.longitude,5);
}

bool fetchOutlook(const Settings& cfg,Outlook& out) {
  String url=weatherUrl(cfg)
    +"&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=5";
  JsonDocument filter,json;
  filter["daily"]=true;
  filter["utc_offset_seconds"]=true;
  return request(url,filter,json) && parseOutlook(json,out);
}

bool fetch(Kind k, const Settings& cfg, Reading& out) {
  String url;
  JsonDocument filter;
  if (k==Forecast) {
    url = weatherUrl(cfg)
        + "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day";
    filter["current"]=true;
  } else if (k==Rates) {
    url="https://cdn.jsdelivr.net/npm/@fawazahmed0/currency-api@latest/v1/currencies/usd.min.json";
    filter["date"]=true;
    for (auto key: {"eur","gbp","irr"}) filter["usd"][key]=true;
  } else if (k==Metal) {
    url="https://api.gold-api.com/price/XAU";
    for (auto key: {"symbol","currency","price"}) filter[key]=true;
  } else {
    url="https://api.coingecko.com/api/v3/simple/price?ids=bitcoin,ethereum,solana&vs_currencies=usd";
    for (auto key: {"bitcoin","ethereum","solana"}) filter[key]["usd"]=true;
  }
  JsonDocument json;
  return request(url,filter,json) && parse(k,json,out);
}

void worker(void*) {
  Settings cfg;
  Data data;
  uint32_t due[Total]{};
  uint32_t dailyDue=0;
  bool firstConfig=true;
  for (;;) {
    Settings incoming;
    if (xQueueReceive(configQueue,&incoming,0)==pdTRUE) {
      if (firstConfig || cfg.latitude!=incoming.latitude || cfg.longitude!=incoming.longitude) {
        data.place=Place{};
        firstConfig=false;
        nearestPlace(incoming,placesStart,placesEnd,data.place);
        data.outlook=Outlook{};
        dailyDue=0;
        data.items[Forecast]=Reading{};
        due[Forecast]=0;
        xQueueOverwrite(dataQueue,&data);
      }
      cfg=incoming;
    }
    if (WiFi.status()==WL_CONNECTED && clockReady(time(nullptr))) {
      auto& f=data.outlook;
      bool midnight=f.updated && !f.failed &&
        (time(nullptr)+f.offset)/86400!=(f.updated+f.offset)/86400;
      if (cfg.includesPage(FourDay) && (!dailyDue || midnight || int32_t(millis()-dailyDue)>=0)) {
        f.failed=!fetchOutlook(cfg,f);
        f.latitude=cfg.latitude; f.longitude=cfg.longitude;
        if (!f.failed) f.updated=time(nullptr);
        dailyDue=millis()+(f.failed?120000UL:3600000UL);
        xQueueOverwrite(dataQueue,&data);
      }
      for (int idx=0;idx<Total;idx++) {
        if (!cfg.includesPage(Overview) && !cfg.includesPage(Weather+idx) &&
            !(idx==Forecast && cfg.includesPage(Digital))) continue;
        if (due[idx] && int32_t(millis()-due[idx])<0) continue;
        Reading& item=data.items[idx];
        item.failed=!fetch(Kind(idx),cfg,item);
        if (!item.failed) {
          item.updated=time(nullptr);
          if (idx==Forecast) {
            item.latitude=cfg.latitude;
            item.longitude=cfg.longitude;
          }
        }
        due[idx]=millis()+1000UL*(item.failed ? 120 : periods[idx]);
        xQueueOverwrite(dataQueue,&data);
        break;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
}
bool start() {
  configQueue=xQueueCreate(1,sizeof(Settings));
  dataQueue=xQueueCreate(1,sizeof(Data));
  return configQueue && dataQueue &&
    xTaskCreate(worker,"feeds",12288,nullptr,1,nullptr)==pdPASS;
}
void configure(const Settings& cfg) { if (configQueue) xQueueOverwrite(configQueue,&cfg); }
bool poll(Data& data) { return dataQueue && xQueueReceive(dataQueue,&data,0)==pdTRUE; }
}
