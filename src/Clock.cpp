#include "Clock.h"

#include "CityData.inc"
const int cityCount = sizeof(cities)/sizeof(City);

bool clockReady(time_t utc) { return utc >= 1704067200; }

static tm splitUtc(time_t t) {
  tm result{};
#ifdef _WIN32
  gmtime_s(&result, &t);
#else
  gmtime_r(&t, &result);
#endif
  return result;
}

tm localClock(time_t utc, int city) {
  const City& c=cities[city];
  int lo=0,hi=c.count;
  while (hi-lo>1) {
    int mid=(hi+lo)/2;
    if (c.changes[mid].minute<=utc/60) lo=mid;
    else hi=mid;
  }
  return splitUtc(utc+c.changes[lo].offset*60);
}
// Day count from 1600-01-01. The modern Persian calendar has 8 leap days per 33 years.
Date jalali(int y, int m, int d) {
  static const int before[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  int gy = y - 1600;
  int days = 365*gy + (gy+3)/4 - (gy+99)/100 + (gy+399)/400 + before[m-1] + d-1;
  if (m>2 && y%4==0 && (y%100!=0 || y%400==0)) ++days;
  days -= 79;
  int jy = 979 + 33*(days/12053);
  days %= 12053;
  jy += 4*(days/1461);
  days %= 1461;
  if (days >= 366) {
    jy += (days-1)/365;
    days = (days-1)%365;
  }
  if (days < 186) return {jy, days/31+1, days%31+1};
  return {jy, (days-186)/30+7, (days-186)%30+1};
}
