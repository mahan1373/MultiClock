#pragma once
#include "Settings.h"
#include <string.h>

// The scheduler runs only on the main loop. Alarm durations use elapsed time,
// so NTP corrections cannot extend a ringing or snoozed alarm.
class AlarmClock {
 public:
  enum Action { None, Stop, Snooze };
  static constexpr uint32_t RingMs=60000, SnoozeMs=300000;

  void tick(const Settings& cfg,time_t utc,uint32_t now,Action action,bool changed=false) {
    if (changed) {
      for (auto& s:slots) {
        if (s.active && (s.city!=cfg.city || !scheduled(cfg,s.minute,s.weekday))) s.active=false;
      }
    }
    bool wasRinging=ringing();
    for (auto& s:slots) {
      if (!s.active) continue;
      if (action==Stop && (s.ringing || !wasRinging)) s.active=false;
      else if (action==Snooze && s.ringing) {
        s.ringing=false;
        s.start=now;
      } else if (s.ringing && now-s.start>=RingMs) s.active=false;
      else if (!s.ringing && now-s.start>=SnoozeMs) {
        s.ringing=true;
        s.start=now;
      }
    }
    if (!clockReady(utc) || (!changed && utc==last)) return;
    last=utc;
    tm local=localClock(utc,cfg.city);
    int date=local.tm_year*366+local.tm_yday;
    if (date!=day || cfg.city!=city) {
      day=date; city=cfg.city;
      memset(fired,0,sizeof fired);
    }
    int minute=local.tm_hour*60+local.tm_min;
    uint8_t mask=1u<<(minute%8);
    if ((fired[minute/8]&mask) || !scheduled(cfg,minute,local.tm_wday)) return;
    // Merge simultaneous alarms and suppress the repeated hour at DST fallback.
    for (auto& s:slots) {
      if (s.active) continue;
      fired[minute/8]|=mask;
      s.active=s.ringing=true;
      s.start=now; s.minute=minute; s.weekday=local.tm_wday; s.city=city;
      break;
    }
  }
  bool ringing() const {
    for (const auto& s:slots) if (s.active && s.ringing) return true;
    return false;
  }
  bool snoozed() const {
    for (const auto& s:slots) if (s.active && !s.ringing) return true;
    return false;
  }
  int remaining(uint32_t now) const {
    uint32_t nearest=SnoozeMs+1;
    for (const auto& s:slots) if (s.active && !s.ringing) {
      uint32_t elapsed=now-s.start;
      if (elapsed<SnoozeMs && SnoozeMs-elapsed<nearest) nearest=SnoozeMs-elapsed;
    }
    return nearest>SnoozeMs?0:(nearest+999)/1000;
  }
  bool sound(uint32_t now) const {
    for (const auto& s:slots) if (s.active && s.ringing) {
      uint32_t age=now-s.start;
      if (age<15000) return age%2500<160;
      if (age<30000) return (age-15000)%1250<180;
      uint32_t phase=(age-30000)%(age<45000?1500:750);
      if (phase<180 || (phase>=320 && phase<500)) return true;
    }
    return false;
  }
 private:
  static bool scheduled(const Settings& cfg,int minute,int weekday) {
    for (int i=0;i<cfg.alarmCount;i++) {
      const auto& a=cfg.alarms[i];
      if (a.enabled && a.minute==minute && (a.days & (1<<weekday))) return true;
    }
    return false;
  }
  struct Slot {
    bool active=false,ringing=false;
    uint32_t start=0;
    int minute=0,weekday=0,city=0;
  } slots[MaxAlarms];
  int day=-1,city=-1;
  time_t last=0;
  uint8_t fired[180]{};
};
