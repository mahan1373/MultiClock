#include "Feeds.h"
#include <math.h>
#include <string.h>

// GeoNames records from scripts/build_places.py: little-endian latitude,
// longitude (180 units/degree), then a null-terminated ASCII name.
bool Feeds::nearestPlace(const Settings& cfg,const uint8_t* ptr,const uint8_t* end,Place& out) {
  const float scale=cosf(cfg.latitude*0.017453293f);
  float limit=0.45f*0.45f; // Avoid assigning a distant city to an isolated point.
  const char* best=nullptr;
  while (end-ptr>=6) {
    float lat=int16_t(ptr[0]|(ptr[1]<<8))/180.f;
    float lon=int16_t(ptr[2]|(ptr[3]<<8))/180.f;
    ptr+=4;
    const auto* stop=static_cast<const uint8_t*>(memchr(ptr,0,end-ptr));
    if (!stop || stop-ptr>20) return false;
    float dy=lat-cfg.latitude,dx=fabsf(lon-cfg.longitude);
    if (dx>180) dx=360-dx;
    dx*=scale;
    float dist=dx*dx+dy*dy;
    if (dist<limit) {
      limit=dist;
      best=reinterpret_cast<const char*>(ptr);
    }
    ptr=stop+1;
  }
  if (!best) return false;
  out.latitude=cfg.latitude;
  out.longitude=cfg.longitude;
  strcpy(out.name,best);
  return true;
}

bool Feeds::parseOutlook(JsonVariantConst json,Outlook& out) {
  auto daily=json["daily"];
  Outlook next;
  if (!json["utc_offset_seconds"].is<int>()) return false;
  next.offset=json["utc_offset_seconds"];
  if (next.offset < -43200 || next.offset>50400) return false;
  // The provider returns today at index zero in the selected location's time zone.
  for (int i=1;i<=4;i++) {
    Day& d=next.days[i-1];
    auto code=daily["weather_code"][i];
    auto lo=daily["temperature_2m_min"][i];
    auto hi=daily["temperature_2m_max"][i];
    const char* date=daily["time"][i] | "";
    if (strlen(date)!=10 || date[4]!='-' || date[7]!='-' ||
        !code.is<int>() || !lo.is<float>() || !hi.is<float>()) return false;
    memcpy(d.date,date+5,5);
    d.date[2]='/';
    d.code=code; d.low=lo; d.high=hi;
    if (d.code<0 || d.code>99 || !(d.low>=-100 && d.high<=70 && d.low<=d.high)) return false;
  }
  out=next;
  return true;
}

bool Feeds::parse(Kind k, JsonVariantConst j, Reading& out) {
  Reading next;
  auto number = [](JsonVariantConst v, float low, float high, float& to) {
    if (!v.is<float>()) return false;
    float x = v.as<float>();
    if (!isfinite(x) || x < low || x > high) return false;
    to = x;
    return true;
  };
  auto price = [&](JsonVariantConst v, int i) {
    return number(v,0.0000001f,1.e10f,next.v[i]);
  };
  if (k==Forecast) {
    auto c=j["current"];
    next.daylight=c["is_day"] | -1;
    if (!number(c["temperature_2m"],-100,70,next.v[0]) ||
        !number(c["relative_humidity_2m"],0,100,next.v[1]) ||
        !number(c["wind_speed_10m"],0,500,next.v[2]) ||
        !number(c["weather_code"],0,99,next.v[3])) return false;
  } else if (k==Rates) {
    auto usd=j["usd"];
    const char* date=j["date"] | "";
    if (!price(usd["eur"],0) || !price(usd["gbp"],1) || !price(usd["irr"],2) ||
        strlen(date)!=10 || date[4]!='-' || date[7]!='-') return false;
    memcpy(next.date,date,11);
  } else if (k==Metal) {
    if (j["symbol"]!="XAU" || j["currency"]!="USD" || !price(j["price"],0)) return false;
  } else if (k==Coins) {
    if (!price(j["bitcoin"]["usd"],0) || !price(j["ethereum"]["usd"],1) ||
        !price(j["solana"]["usd"],2)) return false;
  } else return false;
  out=next;
  return true;
}
