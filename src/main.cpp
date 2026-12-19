#include <Arduino.h>
#include <WiFi.h>
#include <lwip/dns.h>
#include <esp_sntp.h>
#include "Display.h"
#include "Panel.h"
#include "WifiConnection.h"
#include "Controls.h"
#include "Lights.h"

namespace {
Settings cfg;
AlarmClock alarms;
bool buzzing=false, ringing=false;
void buzzer(bool on) {
  digitalWrite(BUZZER_PIN,on==bool(BUZZER_ACTIVE_HIGH)?HIGH:LOW);
  buzzing=on;
}
Feeds::Data data;
Indoor::Reading room;
Controls controls;
uint32_t changedAt;
int indexNow=0;
bool online=false, screen=false;
bool firstConnection=true;
void applyDns() {
  if (!cfg.dns[0][0]) return; // DHCP supplies DNS in automatic mode.
  for (int i=0;i<DNS_MAX_SERVERS;i++) {
    ip_addr_t address{};
    if (i<2 && cfg.dns[i][0]) ipaddr_aton(cfg.dns[i],&address);
    if (!ip_addr_cmp(dns_getserver(i),&address)) dns_setserver(i,&address);
  }
}
}

void setup() {
  for (int pin:{SNOOZE_PIN,NEXT_PIN,STOP_PIN}) pinMode(pin,INPUT_PULLUP);
  pinMode(BUZZER_PIN,OUTPUT);
  buzzer(false);
  Serial.begin(921600);
  screen=Display::begin();
  if (!Indoor::begin()) room.failed=true;
  Serial.printf("Multi Clock | ST7735 init: %s\n",screen?"128x160":"failed");
  WifiConnection::begin();
  if (!Panel::start(cfg)) Serial.println("Panel unavailable");
  Lights::begin();
  if (!Feeds::start()) Serial.println("Feeds unavailable");
  Feeds::configure(cfg);
  Serial.printf("Clock ready | free heap: %u\n",ESP.getFreeHeap());
}

void loop() {
  WifiConnection::tick();
  uint32_t now=millis();
  bool redraw=Panel::poll(cfg);
  if (redraw) {
    indexNow=0;
    changedAt=now;
    Feeds::configure(cfg);
  }
  if (online!=WifiConnection::connected()) {
    online=WifiConnection::connected();
    if (online) {
      Serial.println("WiFi connected");
      applyDns();
      Serial.printf("DNS: %s | NTP first: ntp.tic.ir\n",WiFi.dnsIP().toString().c_str());
      sntp_set_time_sync_notification_cb([](timeval*){Serial.println("NTP response received");});
      configTime(0,0,"ntp.tic.ir","ntp.ultratime.ir","time.google.com");
      firstConnection=false;
      changedAt=now;
    }
    redraw=true;
  }
  static uint32_t dnsChecked=0;
  if (online && now-dnsChecked>5000) {
    dnsChecked=now;
    applyDns(); // Reapply after a DHCP lease renewal.
  }
  bool pairing=WifiConnection::setupMode() || (firstConnection && !online);
  time_t utc=time(nullptr);
  int progress=Panel::progress();
  static time_t last=-1;
  static int lastProgress=-1;
  static bool synced=false, setupAP=false;
  if (!synced && clockReady(utc)) {
    Serial.println("Time synchronized");
    synced=true;
  }
  if (setupAP!=WifiConnection::setupMode()) {
    setupAP=WifiConnection::setupMode();
    controls.network=false;
    redraw=true;
    if (setupAP) Serial.println("Setup AP active");
  }
  auto action=Panel::alarmAction();
  if (controls.snooze.update(!digitalRead(SNOOZE_PIN),now)==Button::Press &&
      action!=AlarmClock::Stop) action=AlarmClock::Snooze;
  if (controls.stop.update(!digitalRead(STOP_PIN),now)==Button::Press) action=AlarmClock::Stop;
  alarms.tick(cfg,utc,now,action,redraw);
  bool sound=alarms.sound(now);
  if (sound!=buzzing) buzzer(sound);
  if (ringing!=alarms.ringing()) {
    ringing=alarms.ringing();
    redraw=true;
  }
  int remaining=alarms.remaining(now);
  static int lastRemaining=0;
  if (remaining!=lastRemaining) {
    lastRemaining=remaining;
    redraw=true;
  }
  Panel::setAlarmState(ringing,remaining);
  auto nav=controls.navigate(!digitalRead(NEXT_PIN),now,ringing || setupAP || progress>=0);
  bool visible=!pairing && clockReady(utc) && !ringing && progress<0 && !controls.network;
  if (!visible || controls.next.pressed() || nav==Controls::Redraw) changedAt=now;
  if (nav==Controls::Redraw) redraw=true;
  if (visible && (nav==Controls::Advance ||
      (cfg.count>1 && now-changedAt>=cfg.durationMs(indexNow)))) {
    changedAt=now;
    indexNow=(indexNow+1)%cfg.count;
    redraw=true;
  }
  static bool dim=false,sleeping=false;
  if (last!=utc || redraw) {
    auto t=clockReady(utc)?localClock(utc,cfg.city):tm{};
    int minute=clockReady(utc)?t.tm_hour*60+t.tm_min:-1;
    dim=cfg.dimAt(minute);
    sleeping=cfg.sleepAt(minute);
  }
  bool awake=controls.awake(now,controls.next.pressed() || controls.snooze.pressed() || controls.stop.pressed());
  bool show=awake || ringing || setupAP || progress>=0;
  int level=show?cfg.dayLevel:sleeping?0:dim?cfg.nightLevel:cfg.dayLevel;
  Lights::tick(now,dim || sleeping,level);
  static bool blank=false;
  if (blank!=(level==0)) { blank=level==0; redraw=true; }
  if (Indoor::poll(room) || Feeds::poll(data) || redraw || last!=utc || lastProgress!=progress) {
    if (screen && !blank && (controls.network || (setupAP && !ringing && progress<0))) {
      String name=WifiConnection::setupMode()?"MultiClock-Setup":WiFi.SSID();
      int hour=clockReady(utc)?localClock(utc,cfg.city).tm_hour:-1;
      Display::network(name.length()?name.c_str():"Disconnected",WiFi.gatewayIP().toString().c_str(),
                       WiFi.RSSI(),cfg.nightAt(hour));
    } else if (screen && !blank) Display::render(cfg,data,indexNow,utc,pairing,progress,ringing,room,remaining);
    last=utc;
    lastProgress=progress;
  }
  vTaskDelay(1); // Yield a scheduler tick to the idle task.
}
