#pragma once
#include <ArduinoJson.h>
#include "Clock.h"
#include <string.h>

enum Page { Digital, Analog, World, Weather, Currency, Gold, Crypto, Room, Overview, FourDay, PageCount };
constexpr int MaxAlarms=10;
struct Alarm {
  int minute=0; // Minutes after midnight in the home city.
  int days=0;   // Bit 0 is Sunday, matching tm_wday.
  bool enabled=false;
};
struct Settings {
  char dns[2][16]{};
  static bool validDns(const char* ip) {
    if (!ip || strlen(ip)>15) return false;
    for (int i=0;i<4;i++) {
      const char* start=ip;
      int value=0;
      while (*ip>='0' && *ip<='9') {
        if (ip-start>=3) return false;
        value=value*10+(*ip++-'0');
      }
      if (ip==start || ip-start>3 || (ip-start>1 && *start=='0') ||
          value>255 || (!i && (!value || value==127 || value>=224))) return false;
      if (i<3 && *ip++!='.') return false;
    }
    return !*ip;
  }
  Alarm alarms[MaxAlarms];
  int alarmCount=0;
  int city = 0, world[4] = {5,7,9,10};
  int theme = 0, interval = 10, count = PageCount;
  bool nightAt(int hour) const {
    // A negative hour means that the clock is still waiting for sync.
    return theme==2 || (theme==0 && (hour<7 || hour>=19));
  }
  enum { Normal, Dim, Scheduled };
  int dimMode=Normal,dimStart=22*60,dimEnd=7*60;
  int dayLevel=100,nightLevel=12,sleepStart=23*60,sleepEnd=7*60;
  bool sleepEnabled=false;
  static bool inWindow(int minute,int start,int end) {
    return minute>=0 && (start<end ? minute>=start && minute<end :
                                    minute>=start || minute<end);
  }
  bool sleepAt(int minute) const {
    return sleepEnabled && inWindow(minute,sleepStart,sleepEnd);
  }
  bool dimAt(int minute) const {
    if (dimMode!=Scheduled) return dimMode==Dim;
    return inWindow(minute,dimStart,dimEnd);
  }
  // Indexed by Page ID, independent of order and visibility.
  uint16_t durations[PageCount]{};
  uint32_t durationMs(int index) const {
    uint16_t seconds=durations[pages[index]];
    return 1000UL*(seconds?seconds:interval);
  }
  int pages[PageCount] = {Overview, Digital, Analog, World, Weather, FourDay, Room, Currency, Gold, Crypto};
  float latitude=35.69f,longitude=51.39f;
  char placeName[21]{};
  static bool validPlace(const char* name) {
    if (!name || strlen(name)>20) return false;
    for (;*name;name++) if (*name<32 || *name>126) return false;
    return true;
  }

  bool includesPage(int page) const {
    for (int i=0;i<count;i++) if (pages[i]==page) return true;
    return false;
  }
  void upgradePages(JsonVariantConst j) {
    if (j["latitude"].isNull() && !includesPage(FourDay)) pages[count++]=FourDay;
    if (!j["roomSupported"] && !includesPage(Room)) pages[count++]=Room;
    if (!j["overviewSupported"] && !includesPage(Overview)) {
      for (int i=count;i>0;i--) pages[i]=pages[i-1];
      pages[0]=Overview;
      count++;
    }
  }

  bool decode(JsonVariantConst j) {
    memset(dns,0,sizeof dns);
    if (!j["dns"].isNull()) {
      if (!j["dns"].is<JsonArrayConst>() || j["dns"].size()!=2) return false;
      for (int i=0;i<2;i++) {
        const char* ip=j["dns"][i].as<const char*>();
        if (!ip || (*ip && !validDns(ip))) return false;
        strcpy(dns[i],ip);
      }
      if (dns[1][0] && !dns[0][0]) return false;
    }
    auto number = [](JsonVariantConst v, int lo, int hi) {
      return v.is<int>() && v.as<int>() >= lo && v.as<int>() <= hi;
    };
    if (!number(j["city"],0,cityCount-1) || !number(j["theme"],0,2) ||
        !number(j["interval"],3,300) || !j["world"].is<JsonArrayConst>() ||
        j["world"].size()!=4 || !j["pages"].is<JsonArrayConst>() ||
        !j["pages"].size() || j["pages"].size()>PageCount) return false;
    city=j["city"]; theme=j["theme"]; interval=j["interval"];
    if (!j["dimMode"].isNull()) {
      if (!number(j["dimMode"],Normal,Scheduled) || !number(j["dimStart"],0,1439) ||
          !number(j["dimEnd"],0,1439)) return false;
      dimMode=j["dimMode"];dimStart=j["dimStart"];dimEnd=j["dimEnd"];
      if (dimStart==dimEnd) return false;
    } else {
      dimMode=Normal;dimStart=1320;dimEnd=420;
    }
    if (!j["dayLevel"].isNull()) {
      if (!number(j["dayLevel"],1,100) || !number(j["nightLevel"],1,100) ||
          !number(j["sleepStart"],0,1439) || !number(j["sleepEnd"],0,1439) ||
          !j["sleepEnabled"].is<bool>()) return false;
      dayLevel=j["dayLevel"]; nightLevel=j["nightLevel"];
      sleepEnabled=j["sleepEnabled"];sleepStart=j["sleepStart"];sleepEnd=j["sleepEnd"];
      if (sleepStart==sleepEnd || nightLevel>dayLevel) return false;
    } else {
      dayLevel=100;nightLevel=12;sleepEnabled=false;sleepStart=1380;sleepEnd=420;
    }
    auto times=j["durations"];
    if (!times.isNull() && (!times.is<JsonArrayConst>() || times.size()!=PageCount)) return false;
    for (int id=0;id<PageCount;id++) {
      if (!times.isNull() && !number(times[id],3,300)) return false;
      durations[id]=times.isNull()?interval:times[id].as<int>();
    }
    if (j["latitude"].isNull() && j["longitude"].isNull()) {
      latitude=cities[city].lat;
      longitude=cities[city].lon;
    } else {
      if (!j["latitude"].is<float>() || !j["longitude"].is<float>()) return false;
      latitude=j["latitude"]; longitude=j["longitude"];
      if (!(latitude>=-90 && latitude<=90 && longitude>=-180 && longitude<=180)) return false;
    }
    const char* label=j["placeName"] | "";
    if (!validPlace(label)) return false;
    strcpy(placeName,label);
    count=j["pages"].size();
    for (int i=0;i<4;i++) {
      if (!number(j["world"][i],0,cityCount-1)) return false;
      world[i]=j["world"][i];
    }
    int used=0;
    for (int i=0;i<count;i++) {
      if (!number(j["pages"][i],0,PageCount-1)) return false;
      pages[i]=j["pages"][i];
      if (used & (1<<pages[i])) return false;
      used |= 1<<pages[i];
    }
    // Older configurations have no alarm list.
    alarmCount=0;
    if (!j["alarms"].isNull()) {
      if (!j["alarms"].is<JsonArrayConst>() || j["alarms"].size()>MaxAlarms) return false;
      for (JsonVariantConst v:j["alarms"].as<JsonArrayConst>()) {
        if (!number(v["minute"],0,1439) || !number(v["days"],1,127) ||
            !v["enabled"].is<bool>()) return false;
        auto& a=alarms[alarmCount++];
        a.minute=v["minute"]; a.days=v["days"]; a.enabled=v["enabled"];
      }
    }
    return true;
  }
  void encode(JsonDocument& j) const {
    j["latitude"]=latitude;
    j["longitude"]=longitude;
    j["placeName"]=placeName;
    j["roomSupported"]=true;
    j["overviewSupported"]=true;
    for (const auto& ip:dns) j["dns"].add(JsonString(ip));
    j["city"]=city; j["theme"]=theme; j["interval"]=interval;
    j["dimMode"]=dimMode;j["dimStart"]=dimStart;j["dimEnd"]=dimEnd;
    j["dayLevel"]=dayLevel;j["nightLevel"]=nightLevel;
    j["sleepEnabled"]=sleepEnabled;j["sleepStart"]=sleepStart;j["sleepEnd"]=sleepEnd;
    for (auto seconds:durations) j["durations"].add(seconds?seconds:interval);
    for (int i:world) j["world"].add(i);
    for (int i=0;i<count;i++) j["pages"].add(pages[i]);
    JsonArray list=j["alarms"].to<JsonArray>();
    for (int i=0;i<alarmCount;i++) {
      JsonObject a=list.add<JsonObject>();
      a["minute"]=alarms[i].minute;
      a["days"]=alarms[i].days;
      a["enabled"]=alarms[i].enabled;
    }
  }
};
