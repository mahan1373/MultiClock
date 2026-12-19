// Desktop tests. See test/run.ps1. Optional arguments are weather, FX, crypto and gold JSON files.
#include "Feeds.h"
#include "AlarmClock.h"
#include "Controls.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>

static time_t stamp(int month,int day,int hour,int minute=0) {
  tm t{};
  t.tm_year=126; t.tm_mon=month-1; t.tm_mday=day;
  t.tm_hour=hour; t.tm_min=minute;
#ifdef _WIN32
  return _mkgmtime(&t);
#else
  return timegm(&t);
#endif
}
int main(int argc,char** argv) {
  Controls keys;
  assert(!keys.awake(0,false));
  assert(keys.awake(0xfffffff0u,true));
  assert(keys.awake(14983,false) && !keys.awake(14984,false));
  assert(keys.navigate(true,0,false)==Controls::None);
  keys.navigate(false,5,false);
  keys.navigate(true,15,false);
  keys.navigate(true,45,false);
  keys.navigate(false,120,false);
  assert(keys.navigate(false,151,false)==Controls::Advance);
  keys.navigate(true,200,false);
  keys.navigate(true,230,false);
  assert(keys.navigate(true,5199,false)==Controls::None && !keys.network);
  assert(keys.navigate(true,5200,false)==Controls::Redraw && keys.network);
  keys.navigate(false,5300,false);
  assert(keys.navigate(false,5340,false)==Controls::None && keys.network);
  assert(keys.navigate(false,35200,false)==Controls::Redraw && !keys.network);
  Button button;
  button.update(true,0xfffffff0);
  assert(button.update(true,20)==Button::Press);
  assert(button.update(true,21)==Button::Idle);
  Settings dim;
  assert(dim.nightAt(-1) && dim.nightAt(6) && !dim.nightAt(7));
  assert(!dim.nightAt(18) && dim.nightAt(19));
  dim.theme=1;
  assert(!dim.nightAt(-1) && !dim.nightAt(23));
  dim.theme=2;
  assert(dim.nightAt(12));
  assert(!dim.dimAt(0));
  dim.dimMode=Settings::Dim;
  assert(dim.dimAt(-1));
  dim.dimMode=Settings::Scheduled;
  assert(!dim.dimAt(-1) && !dim.dimAt(1319) && dim.dimAt(1320) && dim.dimAt(0));
  assert(dim.dimAt(419) && !dim.dimAt(420));
  dim.dimStart=60;dim.dimEnd=100;
  assert(!dim.dimAt(59) && dim.dimAt(60) && !dim.dimAt(100));
  JsonDocument lights;
  dim.dayLevel=75;dim.nightLevel=8;dim.sleepEnabled=true;
  dim.encode(lights);
  Settings restored;
  assert(restored.decode(lights.as<JsonVariantConst>()) && restored.dimAt(77));
  assert(restored.theme==2 && restored.nightAt(12));
  assert(restored.dayLevel==75 && restored.nightLevel==8);
  assert(!restored.sleepAt(-1) && !restored.sleepAt(1379) && restored.sleepAt(1380));
  assert(restored.sleepAt(419) && !restored.sleepAt(420));
  lights["nightLevel"]=85;
  assert(!restored.decode(lights.as<JsonVariantConst>()));
  lights.remove("dayLevel");
  assert(restored.decode(lights.as<JsonVariantConst>()) && !restored.sleepEnabled && restored.dayLevel==100);
  lights["dimEnd"]=60;
  assert(!restored.decode(lights.as<JsonVariantConst>()));
  lights["dimEnd"]=1440;
  assert(!restored.decode(lights.as<JsonVariantConst>()));
  lights.remove("dimMode");
  assert(restored.decode(lights.as<JsonVariantConst>()) && !restored.dimAt(77));
  auto date=[](int y,int m,int d,int jy,int jm,int jd) {
    Date j=jalali(y,m,d);
    assert(j.year==jy && j.month==jm && j.day==jd);
  };
  date(2024,3,20,1403,1,1);
  date(2025,3,20,1403,12,30);
  date(2025,3,21,1404,1,1);
  date(2026,3,21,1405,1,1);
  date(2026,12,15,1405,9,24);
  assert(cityCount>=155);
  auto cityId=[](const char* name){
    for (int i=0;i<cityCount;i++) if (!strcmp(cities[i].name,name)) return i;
    assert(false);return -1;
  };
  assert(cityId("Delhi")==16 && cityId("New York")==7);
  assert(localClock(stamp(1,1,0),cityId("Sydney")).tm_hour==11);
  assert(localClock(stamp(7,1,0),cityId("Sydney")).tm_hour==10);
  assert(localClock(stamp(7,1,0),cityId("Kathmandu")).tm_min==45);
  assert(localClock(stamp(12,1,12),cityId("Vancouver")).tm_hour==5);
  assert(localClock(stamp(12,1,12),cityId("Rasht")).tm_min==30);
  auto tehran=localClock(stamp(12,31,20,30),0);
  assert(tehran.tm_year==127 && tehran.tm_mon==0 && tehran.tm_mday==1 && !tehran.tm_hour && !tehran.tm_min);
  assert(localClock(stamp(3,29,0,59),5).tm_hour==0);
  assert(localClock(stamp(3,29,1),5).tm_hour==2);
  assert(localClock(stamp(10,25,1),6).tm_hour==2);
  assert(localClock(stamp(3,8,6,59),7).tm_hour==1);
  assert(localClock(stamp(3,8,7),7).tm_hour==3);
  assert(localClock(stamp(11,1,6),7).tm_hour==1);
  assert(localClock(stamp(11,1,5),7).tm_hour==1);

  Settings settings,copy;
  Settings old;
  old.count=2;old.pages[0]=World;old.pages[1]=Digital;
  JsonDocument legacy;
  legacy["roomSupported"]=true;
  old.upgradePages(legacy.as<JsonVariantConst>());
  assert(old.count==4 && old.pages[0]==Overview && old.pages[1]==World && old.pages[2]==Digital && old.pages[3]==FourDay);
  old.count=1;old.pages[0]=Overview;
  legacy.clear();old.encode(legacy);
  assert(copy.decode(legacy.as<JsonVariantConst>()) && copy.count==1 && copy.includesPage(Overview));
  old.pages[0]=Digital;
  old.upgradePages(legacy.as<JsonVariantConst>());
  assert(old.count==1 && !old.includesPage(Overview));
  legacy["latitude"]=-33.5;legacy["longitude"]=151.25;
  legacy["placeName"]="Sydney";
  assert(copy.decode(legacy.as<JsonVariantConst>()) && copy.latitude==-33.5 && copy.longitude==151.25);
  assert(std::string(copy.placeName)=="Sydney");
  std::ifstream places("places.bin",std::ios::binary);
  assert(places);
  std::string bytes((std::istreambuf_iterator<char>(places)),{});
  auto first=reinterpret_cast<const uint8_t*>(bytes.data());
  Feeds::Place place;
  auto locate=[&](float lat,float lon) {
    copy.latitude=lat;copy.longitude=lon;
    return Feeds::nearestPlace(copy,first,first+bytes.size(),place);
  };
  assert(!locate(0,0));
  assert(locate(35.69f,51.39f));
  std::cout << place.name << std::endl;
  assert(std::string(place.name)=="Tehran");
  assert(locate(38.08f,46.29f));
  std::cout << place.name << std::endl;
  assert(std::string(place.name)=="Tabriz");
  assert(place.matches(copy));
  copy.longitude+=1;
  assert(!place.matches(copy));
  legacy["latitude"]=91;
  assert(!copy.decode(legacy.as<JsonVariantConst>()));
  JsonDocument daily;
  assert(!deserializeJson(daily,R"({"utc_offset_seconds":12600,"daily":{"time":["2026-12-30","2026-12-31","2027-01-01","2027-01-02","2027-01-03"],"weather_code":[0,1,2,61,71],"temperature_2m_min":[0,-1,0,1,2],"temperature_2m_max":[3,4,5,6,7]}})"));
  Feeds::Outlook f;
  assert(Feeds::parseOutlook(daily.as<JsonVariantConst>(),f));
  assert(std::string(f.days[0].date)=="12/31" && f.days[0].low==-1 && f.days[3].code==71 && std::string(f.days[3].date)=="01/03");
  daily["daily"]["weather_code"].remove(4);
  assert(!Feeds::parseOutlook(daily.as<JsonVariantConst>(),f) && f.days[3].code==71);
  JsonDocument doc;
  settings.encode(doc);
  assert(copy.decode(doc.as<JsonVariantConst>()));
  assert(!copy.dns[0][0]);
  JsonDocument rotation;
  settings.encode(rotation);
  rotation.remove("durations");
  rotation["interval"]=23;
  assert(copy.decode(rotation.as<JsonVariantConst>()));
  for (int i=0;i<PageCount;i++) assert(copy.durationMs(i)==23000);
  copy.durations[Overview]=3;
  copy.durations[Digital]=300;
  copy.pages[0]=Digital;copy.pages[1]=Overview;
  rotation.clear();copy.encode(rotation);
  assert(copy.decode(rotation.as<JsonVariantConst>()));
  assert(copy.durationMs(0)==300000 && copy.durationMs(1)==3000);
  for (auto invalid:{2,301}) {
    rotation["durations"][Weather]=invalid;
    assert(!copy.decode(rotation.as<JsonVariantConst>()));
  }
  rotation["durations"].remove(Weather);
  assert(!copy.decode(rotation.as<JsonVariantConst>()));
  doc["dns"][0]="1.1.1.1";
  doc["dns"][1]="8.8.8.8";
  assert(copy.decode(doc.as<JsonVariantConst>()));
  doc.clear(); copy.encode(doc);
  assert(doc["dns"][0]=="1.1.1.1" && doc["dns"][1]=="8.8.8.8");
  for(auto invalid:{"","0.0.0.0","300.1.1.1","010.0.0.1","1.2.3","1.2.3.4.5","123456789012345","bad"}) {
    doc["dns"][0]=invalid;
    assert(!copy.decode(doc.as<JsonVariantConst>()));
  }
  doc.remove("dns");
  assert(copy.decode(doc.as<JsonVariantConst>()) && !copy.dns[0][0]);
  doc["pages"][0]=1;
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc["pages"].clear();
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc["pages"].add(3); doc["city"]=cityCount;
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc["city"]=0; doc["interval"]=0;
  assert(!copy.decode(doc.as<JsonVariantConst>()));

  Settings cfg;
  cfg.alarmCount=3;
  cfg.alarms[0]={420,1<<6,true}; // Saturday at 07:00 Tehran
  cfg.alarms[1]={421,127,true};
  cfg.alarms[2]={422,127,false};
  doc.clear();
  cfg.encode(doc);
  assert(copy.decode(doc.as<JsonVariantConst>()) && copy.alarmCount==3);
  assert(copy.alarms[0].days==64 && copy.alarms[1].minute==421 && !copy.alarms[2].enabled);
  doc["alarms"][0]["days"]=0;
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc["alarms"][0]["days"]=128;
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc["alarms"][0]["days"]=1;
  doc["alarms"][0]["minute"]=1440;
  assert(!copy.decode(doc.as<JsonVariantConst>()));
  doc.remove("alarms");
  assert(copy.decode(doc.as<JsonVariantConst>()) && copy.alarmCount==0);

  AlarmClock alarms;
  const time_t sat=stamp(3,21,3,30);
  const uint32_t base=0xfffffff0; // Exercise millis rollover.
  auto run=[&](int seconds,AlarmClock::Action action=AlarmClock::None) {
    alarms.tick(cfg,sat+seconds,base+seconds*1000u,action);
  };
  alarms.tick(cfg,0,0,AlarmClock::None);
  assert(!alarms.ringing());
  run(-1);assert(!alarms.ringing());
  run(0);assert(alarms.ringing() && alarms.sound(base));
  assert(!alarms.sound(base+200) && !alarms.sound(base+340));
  assert(alarms.sound(base+2500) && alarms.sound(base+16250));
  assert(alarms.sound(base+30340) && alarms.sound(base+45750));
  run(3,AlarmClock::Snooze);assert(!alarms.ringing() && alarms.snoozed());
  assert(alarms.remaining(base+3000)==300 && alarms.remaining(base+4000)==299);
  run(60);assert(alarms.ringing() && alarms.snoozed());
  run(62,AlarmClock::Stop);assert(!alarms.ringing() && alarms.snoozed());
  run(65);assert(!alarms.ringing());
  run(120);assert(!alarms.ringing());
  run(302);assert(!alarms.ringing());
  assert(alarms.remaining(base+302500)==1);
  run(303);assert(alarms.ringing());
  assert(!alarms.remaining(base+303000));
  run(363);assert(!alarms.ringing());
  run(86400);assert(!alarms.ringing());
  run(7*86400);assert(alarms.ringing());
  cfg.alarms[0].enabled=false;
  alarms.tick(cfg,sat+7*86400,base,AlarmClock::None,true);
  assert(!alarms.ringing());
  AlarmClock fallback;
  cfg.city=7; cfg.alarmCount=1; cfg.alarms[0]={90,1,true};
  fallback.tick(cfg,stamp(11,1,5,30),1,AlarmClock::None);
  assert(fallback.ringing());
  fallback.tick(cfg,stamp(11,1,6,30),3600001,AlarmClock::None);
  assert(!fallback.ringing());
  puts("PASS weekly alarms, snooze, overlap, stop, timeout, DST, validation and persistence format");

  using namespace Feeds;
  Reading result;
  result.v[0]=42;
  for (int i=0;i<Total;i++) {
    assert(!parse(Kind(i),doc.as<JsonVariantConst>(),result));
    assert(result.v[0]==42);
  }
  const Kind cases[]={Forecast,Rates,Coins,Metal};
  const char* samples[]={
    R"({"current":{"is_day":0,"temperature_2m":-2.5,"weather_code":0,"wind_speed_10m":0,"relative_humidity_2m":32}})",
    R"({"usd":{"eur":0.92,"gbp":0.75,"irr":800000},"date":"2026-03-21"})",
    R"({"bitcoin":{"usd":45000},"ethereum":{"usd":2000},"solana":{"usd":50}})",
    R"({"symbol":"XAU","currency":"USD","price":3200})"
  };
  for (int i=0;i<Total;i++) {
    assert(!deserializeJson(doc,samples[i]));
    assert(parse(cases[i],doc.as<JsonVariantConst>(),result));
    if (cases[i]==Forecast) {
      assert(result.daylight==0);
      Settings location;
      result.latitude=location.latitude;
      result.longitude=location.longitude;
      location.city=2;
      assert(result.matchesLocation(location));
      location.latitude+=0.1f;
      assert(!result.matchesLocation(location));
      location.latitude=result.latitude;
      location.longitude-=0.1f;
      assert(!result.matchesLocation(location));
    }
    if (argc==5) {
      std::ifstream in(argv[i+1]);
      assert(in && !deserializeJson(doc,in));
      assert(parse(cases[i],doc.as<JsonVariantConst>(),result));
      printf("Live sample %d OK\n",i);
    }
  }
  puts("PASS calendar, DST, settings, feeds");
}
