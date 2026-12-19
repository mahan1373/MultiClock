#pragma once
#include <stdint.h>
#include <time.h>

struct Change { int32_t minute; int16_t offset; };
struct City {
  const char* name;
  const char* fa;
  float lat, lon;
  const Change* changes;
  int count;
};
extern const City cities[];
extern const int cityCount;
struct Date { int year, month, day; };
Date jalali(int year, int month, int day);
tm localClock(time_t utc, int city);
bool clockReady(time_t utc);
