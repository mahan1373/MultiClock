#pragma once
#include "Settings.h"
#include "AlarmClock.h"
namespace Panel {
bool start(Settings& settings);
bool poll(Settings& settings);
int progress();
AlarmClock::Action alarmAction();
void setAlarmState(bool ringing,int remaining);
}
