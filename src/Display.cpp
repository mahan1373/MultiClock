#include "Display.h"
#include "Portrait.h"
#include "WifiConnection.h"
#include <math.h>

namespace {
using namespace UI;
const char* titles[]={"","ANALOG","WORLD TIME","WEATHER","CURRENCIES","GOLD","CRYPTO","ROOM"};
const char* days[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
const char* months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};

void center(int y,int h,const char* s,Color c) { text(64,y,h,s,c); }
void card(int y,int h) { screen.fillRoundRect(5,y,118,h,7,p.tile); }
void dots(int count,int current,Color accent) {
  for(int i=0;i<count;i++) {
    int x=64+(2*i-count+1)*4;
    if(i==current) screen.fillRoundRect(x-2,153,5,3,1,accent);
    else screen.fillCircle(x,154,1,p.track);
  }
}
int nextAlarm(const Settings& cfg,const tm& t) {
  int now=t.tm_hour*60+t.tm_min;
  int best=8*1440;
  for(int i=0;i<cfg.alarmCount;i++) {
    auto& a=cfg.alarms[i];
    if(!a.enabled) continue;
    for(int d=0;d<=7;d++) {
      int at=d*1440+a.minute;
      if(at>now && at<best && (a.days & (1<<((d+t.tm_wday)%7)))) best=at;
    }
  }
  return best==8*1440?-1:best%1440;
}
void digital(const Settings& cfg,const tm& t,bool night,int alarm,const Feeds::Reading& weather,time_t utc) {
  char b[48];
  snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
  text(53,45,27,b,p.ink,Center,94);
  snprintf(b,sizeof b,"%02d",t.tm_sec);
  text(113,44,11,b,p.mint);
  landscape(night);
  snprintf(b,sizeof b,"%s  %02d %s %04d",days[t.tm_wday],t.tm_mday,months[t.tm_mon],1900+t.tm_year);
  center(107,8,b,p.muted);
  Date d=jalali(t.tm_year+1900,t.tm_mon+1,t.tm_mday);
  snprintf(b,sizeof b,"%04d / %02d / %02d",d.year,d.month,d.day);
  center(125,12,b,p.ink);
  bool haveWeather=weather.updated && weather.matchesLocation(cfg) && !weather.failed &&
                   utc>=weather.updated && utc-weather.updated<=Feeds::periods[0]+30;
  if(alarm>=0) {
    bell(13,139,3,p.mint);
    snprintf(b,sizeof b,"%02d:%02d",alarm/60,alarm%60);
    text(40,143,9,b,p.ink);
  }
  if(haveWeather) {
    cloud(78,140,4);
    snprintf(b,sizeof b,"%.0f C",weather.v[0]);
    text(105,143,9,b,p.ink,Center,36);
  }
  if(alarm<0) text(34,143,7,"NO ALARM",p.muted);
}
void analog(const tm& t,int city) {
  char b[24];
  screen.fillCircle(64,74,54,p.tile);
  for(int i=0;i<60;i++) ray(64,74,i,i%5?49:46,51,i<=t.tm_sec?p.mint:p.muted);
  for(int n=1;n<=12;n++) {
    float q=n*PI/6;
    snprintf(b,sizeof b,"%d",n);
    text(64+round(38*sin(q)),77-round(38*cos(q)),n%3?7:9,b,n%3?p.muted:p.ink);
  }
  text(64,60,6,cities[city].name,p.mint,Center,50);
  snprintf(b,sizeof b,"%02d",t.tm_mday);
  screen.fillRoundRect(82,68,13,11,2,p.bg);
  text(88,76,6,b,p.ink);
  ray(64,74,(t.tm_hour%12)*5+t.tm_min/12.f,0,25,p.ink,4);
  ray(64,74,t.tm_min+t.tm_sec/60.f,0,36,p.mint,2);
  ray(64,74,t.tm_sec,-8,45,p.orange);
  screen.fillCircle(64,74,3,p.orange);
  screen.drawPixel(64,74,p.bg);
  snprintf(b,sizeof b,"%02d:%02d:%02d",t.tm_hour,t.tm_min,t.tm_sec);
  center(144,11,b,p.ink);
}
void world(const Settings& cfg,time_t utc) {
  for(int i=0;i<4;i++) {
    int y=22+32*i,city=cfg.world[i];
    tm t=localClock(utc,city);
    char b[20];
    card(y,28);
    if(t.tm_hour>=7 && t.tm_hour<19) sun(17,y+14,4);
    else moon(17,y+14,6,p.tile);
    text(28,y+11,8,cities[city].name,p.ink,Left,53);
    snprintf(b,sizeof b,"%02d %s",t.tm_mday,months[t.tm_mon]);
    text(28,y+22,6,b,p.muted,Left);
    snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
    text(118,y+19,10,b,p.ink,Right,36);
  }
}
const char* conditions(int code) {
  if(code==0) return "Clear";
  if(code<=2) return "Partly cloudy";
  if(code==3) return "Overcast";
  if(code<=48) return "Fog";
  if(code<=57) return "Drizzle";
  if(code<=67) return "Rain";
  if(code<=77 || code==85 || code==86) return "Snow";
  if(code<=82) return "Showers";
  return "Thunderstorm";
}
void weatherPage(const float* v,bool night) {
  char b[32];
  int code=v[3];
  if(code<=2) {
    int x=code?76:64,y=code?49:56;
    if(night) moon(x,y,code?14:19,p.bg);
    else sun(x,y,code?12:15);
  }
  if(code) cloud(code<=2?56:64,code<=2?64:55,15);
  if(code>3 && code<=48) {
    for(int i=0;i<3;i++) screen.drawFastHLine(42+i%2*6,69+i*4,39,p.muted);
  } else if(code>=95) {
    screen.fillTriangle(64,61,57,73,71,68,p.gold);
    screen.fillTriangle(62,70,71,68,63,82,p.gold);
  } else if(code>48) {
    bool snow=(code>=71 && code<=77) || code==85 || code==86;
    for(int x=49;x<=79;x+=10) {
      if(snow) screen.fillCircle(x,73,2,p.blue);
      else screen.drawLine(x,69,x-3,76,p.blue);
    }
  }
  snprintf(b,sizeof b,"%.1f C",v[0]);
  center(101,19,b,p.ink);
  center(114,8,conditions(code),p.blue);
  card(120,18);
  screen.fillTriangle(16,123,13,129,19,129,p.blue);
  screen.fillCircle(16,130,3,p.blue);
  snprintf(b,sizeof b,"%.0f%%",v[1]);
  text(37,133,8,b,p.ink);
  for(int i=0;i<3;i++) screen.drawFastHLine(56+i%2*3,126+3*i,10,p.mint);
  snprintf(b,sizeof b,"%.1f km/h",v[2]);
  text(95,133,8,b,p.ink,Center,49);
}
void market(int page,const float* v) {
  char b[40];
  if(page==Gold) {
    bullion();
    center(84,8,"XAU / USD",p.gold);
    snprintf(b,sizeof b,"$%.2f",v[0]);
    center(104,16,b,p.ink);
    center(115,7,"Per troy ounce",p.muted);
    card(120,18);
    text(12,132,7,"24K / 1 g",p.muted,Left);
    snprintf(b,sizeof b,"$%.2f",v[0]/31.1034768);
    text(116,133,10,b,p.gold,Right,58);
    return;
  }
  const char* fx[]={"EUR / USD","GBP / USD","USD / IRR"};
  const char* coins[]={"Bitcoin","Ethereum","Solana"};
  const char* symbols[]={"EUR","GBP","USD","BTC","ETH","SOL"};
  Color hues[]={p.blue,p.mint,p.gold,p.gold,p.blue,p.mint};
  for(int i=0;i<3;i++) {
    int y=22+i*39,k=i+(page==Crypto?3:0);
    card(y,35);
    screen.fillCircle(23,y+17,13,hues[k]);
    text(23,y+20,7,symbols[k],p.bg);
    text(42,y+12,7,page==Currency?fx[i]:coins[i],p.muted,Left);
    if(page==Crypto) snprintf(b,sizeof b,"$%.2f",v[i]);
    else if(i==2) snprintf(b,sizeof b,"%.0f",v[i]);
    else snprintf(b,sizeof b,"%.4f",1/v[i]);
    text(42,y+28,12,b,p.ink,Left,77);
  }
}
void feedPage(int page,const Feeds::Reading& r,const Settings& cfg,time_t utc,bool night) {
  if(!r.updated || (page==Weather && !r.matchesLocation(cfg))) {
    wifi(64,74,4,r.failed?p.orange:p.blue);
    center(102,9,r.failed?"Data unavailable":"Loading data...",p.ink);
    center(122,8,WifiConnection::connected()?"Please wait":"WiFi offline",p.muted);
    return;
  }
  if(page==Weather) weatherPage(r.v,r.daylight<0?night:r.daylight==0);
  else market(page,r.v);
  bool stale=r.failed || !WifiConnection::connected() || utc<r.updated ||
             utc-r.updated>Feeds::periods[page-Weather]+30;
  tm t=localClock(r.updated,cfg.city);
  char b[40];
  if(page==Currency) snprintf(b,sizeof b,"%s %s",stale?"STALE":"REF",r.date);
  else snprintf(b,sizeof b,"%s %02d:%02d",stale?"STALE":"Updated",t.tm_hour,t.tm_min);
  center(147,7,b,stale?p.orange:p.muted);
}

void overview(const Settings& cfg,const Feeds::Data& data,const Indoor::Reading& room,const tm& t,time_t utc) {
  char b[40];
  snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
  text(4,22,19,b,p.ink,Left,68);
  text(124,10,7,cities[cfg.city].name,p.mint,Right,48);
  int alarm=nextAlarm(cfg,t);
  if(alarm>=0) {
    bell(86,19,3,p.gold);
    snprintf(b,sizeof b,"%02d:%02d",alarm/60,alarm%60);
    text(124,23,8,b,p.gold,Right);
  } else text(124,22,7,days[t.tm_wday],p.muted,Right);
  Date date=jalali(t.tm_year+1900,t.tm_mon+1,t.tm_mday);
  snprintf(b,sizeof b,"%04d/%02d/%02d",date.year,date.month,date.day);
  text(4,34,7,b,p.mint,Left,59);
  snprintf(b,sizeof b,"%04d/%02d/%02d",1900+t.tm_year,t.tm_mon+1,t.tm_mday);
  text(124,34,7,b,p.muted,Right,59);

  bool online=WifiConnection::connected();
  auto fresh=[&](int kind){
    const auto& r=data.items[kind];
    return online && r.updated && !r.failed && utc>=r.updated && utc-r.updated<=Feeds::periods[kind]+30;
  };
  const auto& w=data.items[Feeds::Forecast];
  screen.fillRoundRect(3,39,122,30,5,p.tile);
  for(int i=0;i<2;i++){
    int x=34+60*i;
    text(x,49,7,i?"OUT":"ROOM",i?p.blue:p.orange);
    bool ok=i?(fresh(Feeds::Forecast)&&w.matchesLocation(cfg)):room.valid;
    if(ok) snprintf(b,sizeof b,"%.0fC  %.0f%%",i?w.v[0]:room.celsius,i?w.v[1]:room.humidity);
    text(x,63,9,ok?b:"--",p.ink,Center,55);
  }
  screen.drawFastVLine(64,44,20,p.track);
  for(int i=0;i<4;i++) {
    int x=4+62*(i%2), y=81+12*(i/2);
    tm local=localClock(utc,cfg.world[i]);
    const char* name=cities[cfg.world[i]].name;
    if (!strcmp(name,"New York")) name="NYC";
    else if (!strcmp(name,"Los Angeles")) name="LA";
    else if (!strcmp(name,"Vancouver")) name="Van.";
    else if (!strcmp(name,"Istanbul")) name="Istan.";
    else if (!strcmp(name,"Mashhad")) name="Mash.";
    else if (!strcmp(name,"Isfahan")) name="Isf.";
    else if (!strcmp(name,"Toronto")) name="Tor.";
    else if (!strcmp(name,"Beijing")) name="BJ";
    char shortName[6]{};
    if (strlen(name)>6) {
      memcpy(shortName,name,4);
      shortName[4]='.';
      name=shortName;
    }
    text(x,y,7,name,p.muted,Left,31);
    snprintf(b,sizeof b,"%02d:%02d",local.tm_hour,local.tm_min);
    text(x+58,y,7,b,p.ink,Right,26);
  }
  screen.drawFastHLine(4,98,120,p.track);
  const auto& rates=data.items[Feeds::Rates];
  const auto& coins=data.items[Feeds::Coins];
  const auto& gold=data.items[Feeds::Metal];
  auto quote=[&](int x,int y,const char* label,int kind,float number,int digits) {
    text(x,y,7,label,kind==Feeds::Rates?p.mint:p.gold,Left,20);
    bool ok=fresh(kind);
    if(ok) snprintf(b,sizeof b,"%.*f",digits,number);
    text(x+58,y,8,ok?b:"--",p.ink,Right,37);
  };
  quote(4,110,"IRR",Feeds::Rates,rates.v[2],0);
  quote(4,122,"EUR",Feeds::Rates,rates.v[0]>0?1/rates.v[0]:0,3);
  quote(4,134,"GBP",Feeds::Rates,rates.v[1]>0?1/rates.v[1]:0,3);
  quote(4,146,"XAU",Feeds::Metal,gold.v[0],0);
  quote(66,110,"BTC",Feeds::Coins,coins.v[0],0);
  quote(66,122,"ETH",Feeds::Coins,coins.v[1],0);
  quote(66,134,"SOL",Feeds::Coins,coins.v[2],1);
  quote(66,146,"24K",Feeds::Metal,gold.v[0]/31.1034768f,1);
}
void outlookPage(const Settings& cfg,const Feeds::Outlook& f,time_t utc) {
  char b[48];
  center(12,9,"4 DAY FORECAST",p.blue);
  if (!f.updated || f.latitude!=cfg.latitude || f.longitude!=cfg.longitude) {
    wifi(64,78,4,p.blue);
    center(105,9,f.failed?"Data unavailable":"Loading...",p.ink);
    center(122,8,WifiConnection::connected()?"Please wait":"WiFi offline",p.muted);
    return;
  }
  bool stale=f.failed || !WifiConnection::connected() || utc<f.updated || utc-f.updated>3660 ||
             (utc+f.offset)/86400!=(f.updated+f.offset)/86400;
  for(int i=0;i<4;i++) {
    auto& d=f.days[i];
    int y=30+27*i;
    card(y,24);
    if(d.code<3) sun(17,y+11,4);
    if(d.code) cloud(18,y+(d.code>=51?11:14),5);
    if(d.code>=51) {
      bool snow=(d.code>=71 && d.code<=77) || d.code==85 || d.code==86;
      for(int x=14;x<=22;x+=4) {
        if(snow) screen.fillCircle(x,y+17,1,p.blue);
        else screen.drawLine(x,y+16,x-1,y+19,p.blue);
      }
    }
    text(30,y+10,7,d.date,p.ink,Left);
    text(30,y+20,7,conditions(d.code),p.muted,Left,86);
    snprintf(b,sizeof b,"%ld",lround(d.low));
    text(87,y+11,9,b,p.blue,Right);
    snprintf(b,sizeof b,"%ld",lround(d.high));
    text(116,y+11,9,b,p.orange,Right);
  }
  if(stale) center(147,7,"STALE",p.orange);
  else {
    text(9,147,7,"MM/DD",p.muted,Left);
    text(78,147,7,"MIN",p.blue);
    text(107,147,7,"MAX",p.orange);
    text(52,147,7,"C",p.ink);
  }
}
void indoorPage(const Indoor::Reading& room) {
  char b[24];
  if (!room.valid) {
    center(56,10,room.failed?"Sensor error":"Reading...",p.orange);
    center(77,8,"DHT11 / GPIO 19",p.muted);
  } else {
    card(20,43);
    screen.fillRoundRect(19,29,8,19,4,p.orange);
    screen.fillCircle(23,49,7,p.orange);
    screen.drawFastVLine(22,33,8,p.tile);
    text(38,33,8,"Temperature",p.muted,Left);
    snprintf(b,sizeof b,"%.1f C",room.celsius);
    text(38,56,17,b,p.ink,Left,79);
    card(67,43);
    screen.fillTriangle(23,76,14,92,32,92,p.blue);
    screen.fillCircle(23,93,9,p.blue);
    screen.fillCircle(20,95,2,p.tile);
    text(38,80,8,"Humidity",p.muted,Left);
    snprintf(b,sizeof b,"%.0f%%",room.humidity);
    text(38,103,17,b,p.ink,Left,79);
  }
  text(8,125,8,"IP",p.muted,Left);
  text(120,125,9,WifiConnection::connected()?WifiConnection::address().c_str():"Offline",p.ink,Right,96);
  text(8,144,8,"Panel PIN",p.muted,Left);
  text(120,145,14,WifiConnection::pin(),p.mint,Right);
}
void syncAccess() {
  card(119,26);
  text(11,136,8,"Panel PIN",p.muted,Left);
  text(116,139,14,WifiConnection::pin(),p.mint,Right);
  center(157,8,WifiConnection::address().c_str(),p.blue);
}
void status(const tm& t,int city,int progress,bool ringing,bool pairing,const Indoor::Reading& room) {
  bool ap=WifiConnection::setupMode();
  const char* title=progress>=0?"UPDATE":ringing?"ALARM":pairing?(ap?"WI-FI":"SETUP"):"TIME SYNC";
  text(7,14,8,title,ringing?p.orange:p.mint,Left);
  if (!pairing && !ringing && progress<0 && room.valid) {
    char b[28];
    card(24,62);
    center(41,8,"ROOM",p.mint);
    snprintf(b,sizeof b,"%.1f C",room.celsius);
    center(63,15,b,p.ink);
    snprintf(b,sizeof b,"Humidity  %.0f%%",room.humidity);
    center(79,8,b,p.blue);
    center(108,10,"Syncing time",p.ink);
    syncAccess();
    return;
  }
  screen.fillCircle(64,57,34,p.tile);
  if(progress>=0 || (!ringing && !pairing)) {
    for(int i=0;i<100;i++) ray(64,57,i*.6f,28,30,i<(progress<0?32:progress)?p.mint:p.track,2);
    if(progress>=0) {
      char b[16];
      snprintf(b,sizeof b,"%d%%",progress);
      center(63,14,b,p.ink);
    } else {
      ray(64,57,0,0,16,p.ink,3);
      ray(64,57,21,0,15,p.ink,3);
    }
    center(112,11,progress>=0?"Updating...":"Syncing time",p.ink);
    if(progress>=0) {
      center(134,8,"Keep power connected",p.muted);
    } else {
      syncAccess();
    }
  } else if(ringing) {
    bell(64,56,11,p.orange);
    for(int side:{-1,1}) for(int r:{18,23})
      for(int k=-10;k<=10;k++) screen.drawPixel(64+side*round(sqrt(r*r-k*k)),56+k,p.orange);
    char b[12];
    snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
    center(118,22,b,p.ink);
    center(132,8,cities[city].name,p.orange);
    center(144,7,"STOP / SNOOZE +5 min",p.muted);
    center(155,7,"Use buttons or panel",p.muted);
  } else {
    wifi(64,73,6,p.mint);
    center(108,10,ap?"WiFi setup":"Connecting...",p.ink);
    center(132,9,"Hold PAGE 5s",p.mint);
    center(148,7,"for network and PIN",p.muted);
  }
}
}

void Display::network(const char* ssid,const char* gateway,int signal) {
  theme(true);
  bool ap=WifiConnection::setupMode();
  char b[40];
  center(13,9,ap?"WI-FI SETUP":"NETWORK",p.mint);
  card(19,31);
  center(30,7,ap?"Connect to WiFi":"WiFi SSID",p.muted);
  if (strlen(ssid)>17) {
    char part[18]{};
    memcpy(part,ssid,17);
    center(39,7,part,p.ink);
    center(48,7,ssid+17,p.ink);
  } else center(44,9,ssid,p.ink);
  if(ap) {
    center(60,7,"WiFi password",p.muted);
    center(73,10,WifiConnection::setupPassword,p.gold);
  } else if(WifiConnection::connected()) {
    snprintf(b,sizeof b,"GW %s",gateway);
    center(61,7,b,p.muted);
    snprintf(b,sizeof b,"Signal %d dBm",signal);
    center(72,7,b,p.blue);
  } else center(63,8,"WiFi offline",p.orange);
  center(85,7,"Panel address (HTTP)",p.muted);
  center(99,10,WifiConnection::address().c_str(),p.ink);
  card(105,37);
  center(116,7,"PANEL PIN",p.muted);
  center(137,17,WifiConnection::pin(),p.mint);
  center(155,7,ap?"Open panel to set WiFi":"PAGE to close",p.muted);
  Lcd::present(screen.getBuffer());
}
bool Display::begin() { return screen.getBuffer() && Lcd::begin(); }

void Display::render(const Settings& cfg,const Feeds::Data& data,int index,time_t utc,bool pairing,int progress,bool ringing,const Indoor::Reading& room,int remaining) {
  bool ready=clockReady(utc);
  tm t=ready?localClock(utc,cfg.city):tm{};
  bool night=cfg.theme==2 || (!cfg.theme && (!ready || t.tm_hour<7 || t.tm_hour>=19));
  theme(night);
  if(progress>=0 || ringing || pairing || !ready) status(t,cfg.city,progress,ringing,pairing,room);
  else if(cfg.pages[index]==FourDay) {
    outlookPage(cfg,data.outlook,utc);
    dots(cfg.count,index,p.blue);
  }
  else if(cfg.pages[index]==Overview) {
    overview(cfg,data,room,t,utc);
    dots(cfg.count,index,p.mint);
  }
  else {
    int page=cfg.pages[index];
    Color accent=page==Weather || page==World?p.blue:page==Gold || page==Crypto?p.gold:p.mint;
    text(7,14,8,page==Digital?cities[cfg.city].name:titles[page],accent,Left,83);
    if(page<=Analog) {
      int alarm=nextAlarm(cfg,t);
      if(alarm>=0) bell(101,9,3,p.mint);
      wifi(115,14,1,WifiConnection::connected()?p.mint:p.orange);
      if(page==Digital) digital(cfg,t,night,alarm,data.items[Feeds::Forecast],utc);
      else analog(t,cfg.city);
    } else {
      char b[12];
      snprintf(b,sizeof b,"%02d:%02d",t.tm_hour,t.tm_min);
      text(121,14,8,b,p.ink,Right);
      if(page==World) world(cfg,utc);
      else if(page==Room) indoorPage(room);
      else feedPage(page,data.items[page-Weather],cfg,utc,night);
    }
    dots(cfg.count,index,accent);
  }
  if(remaining && progress<0 && !ringing && !pairing && ready) {
    char countdown[24];
    snprintf(countdown,sizeof countdown,"SNOOZE  %02d:%02d",remaining/60,remaining%60);
    screen.fillRect(0,149,128,11,p.bg);
    center(158,8,countdown,p.gold);
  }
  if(progress<0 && !ringing && !pairing && ready &&
     (cfg.pages[index]==Weather || cfg.pages[index]==FourDay)) {
    const char* name=cfg.placeName[0]?cfg.placeName:
      (data.place.matches(cfg)?data.place.name:"Selected area");
    text(64,cfg.pages[index]==Weather?28:25,8,name,p.muted,Center,116);
  }
  Lcd::present(screen.getBuffer());
}
