#pragma once
#include "Feeds.h"
#include "Indoor.h"
namespace Display {
bool begin();
void network(const char* ssid,const char* gateway,int signal,bool night);
void render(const Settings& cfg,const Feeds::Data& data,int index,time_t utc,bool pairing,int progress,bool ringing=false,const Indoor::Reading& room={},int remaining=0);
}

