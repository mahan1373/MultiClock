#include "Lights.h"
#include <Arduino.h>
#include <math.h>

namespace {
constexpr int externalChannel=1,boardChannel=2;
static_assert(PWM_RESOLUTION==8 && LCD_PWM_CHANNEL==0,"Check light PWM channels");
}

void Lights::begin() {
  ledcSetup(externalChannel,PWM_FREQ,PWM_RESOLUTION);
  ledcAttachPin(LED_PIN,externalChannel);
#if BOARD_LED_PIN != LCD_DC
  ledcSetup(boardChannel,PWM_FREQ,PWM_RESOLUTION);
  ledcAttachPin(BOARD_LED_PIN,boardChannel);
#endif
}

void Lights::tick(uint32_t now,bool dim,int percent) {
  static int backlight=-1;
  static uint32_t previous=0;
  int target=(percent*255+50)/100;
  if (target==backlight && now-previous<12) return;
  previous=now;
  if (target!=backlight) {
    ledcWrite(LCD_PWM_CHANNEL,target);
    backlight=target;
  }
  // Soft four-second breathing cycle with a longer dark trough.
  float glow=0.5f-0.5f*cosf((now%4000)*0.00157079633f);
  ledcWrite(externalChannel,dim?0:int(200*glow*glow));
  int phase=now%3200;
#if BOARD_LED_PIN == LCD_DC
  // With shared DC, never attach PWM. Only change the line between SPI writes.
  digitalWrite(BOARD_LED_PIN,!dim && (phase<75 || (phase>=180 && phase<280)));
#else
  // Two soft pulses with a quieter second beat.
  int beat=max(0,160-abs(phase-160))+max(0,110-abs(phase-490));
  ledcWrite(boardChannel,dim?0:beat*beat/160);
#endif
}
