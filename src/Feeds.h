#pragma once
#include "Settings.h"

namespace Feeds {
enum Kind { Forecast, Rates, Metal, Coins, Total };
struct Reading {
  float v[4]{};
  time_t updated = 0;
  bool failed = false;
  char date[11]{};
  float latitude=0,longitude=0;
  int daylight=-1;
  bool matchesLocation(const Settings& cfg) const {
    return latitude==cfg.latitude && longitude==cfg.longitude;
  }
};
struct Day {
  char date[6]{};
  int code=0;
  float low=0,high=0;
};
struct Outlook {
  Day days[4];
  float latitude=0,longitude=0;
  time_t updated=0;
  int offset=0;
  bool failed=false;
};
bool parseOutlook(JsonVariantConst json,Outlook& out);
struct Place {
  float latitude=0,longitude=0;
  char name[21]{};
  bool matches(const Settings& cfg) const {
    return name[0] && latitude==cfg.latitude && longitude==cfg.longitude;
  }
};
bool nearestPlace(const Settings& cfg,const uint8_t* begin,const uint8_t* end,Place& out);
struct Data { Reading items[Total]; Outlook outlook; Place place; };
constexpr uint32_t periods[] = {900, 21600, 300, 60};
bool parse(Kind kind, JsonVariantConst json, Reading& out);
bool start();
void configure(const Settings& settings);
bool poll(Data& data);
}
