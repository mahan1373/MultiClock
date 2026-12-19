#include "Lcd.h"
#include <Adafruit_ST7735.h>
#include <SPI.h>

namespace {
Adafruit_ST7735 panel(LCD_CS,LCD_DC,LCD_RST);
static_assert(LCD_ROTATION==0 || LCD_ROTATION==2,"Portrait rotation only");
static_assert(LCD_CS!=BACKLIGHT_PIN,"LCD select and backlight must be separate");
}
bool Lcd::begin() {
  // The LCD is write-only. Leave GPIO19 free for the DHT11.
  SPI.begin(LCD_SCK,-1,LCD_MOSI,LCD_CS);
  ledcSetup(LCD_PWM_CHANNEL,PWM_FREQ,PWM_RESOLUTION);
  ledcAttachPin(BACKLIGHT_PIN,LCD_PWM_CHANNEL);
  ledcWrite(LCD_PWM_CHANNEL,0);
  panel.initR(LCD_TAB);
  panel.setRotation(LCD_ROTATION);
  panel.fillScreen(0);
  return panel.width()==Width && panel.height()==Height;
}
void Lcd::present(uint16_t* pixels) {
  // DC shares the board LED. Transfer only changed 16x8 tiles, combining
  // adjacent tiles into strips. Avoid allocating a second 40 KB canvas.
  constexpr int w=16,h=8;
  static uint32_t previous[Height/h][Width/w]{};
  static bool first=true;
  static uint16_t strip[Width*h];
  int idleLevel=digitalRead(LCD_DC);
  panel.startWrite();
  for (int y=0;y<Height;y+=h) {
    int left=Width,right=0;
    for (int x=0;x<Width;x+=w) {
      uint32_t sum=2166136261u;
      for (int row=0;row<h;row++) {
        const uint16_t* line=pixels+(y+row)*Width+x;
        for (int i=0;i<w;i++) sum=(sum^line[i])*16777619u;
      }
      auto& last=previous[y/h][x/w];
      if (first || last!=sum) {
        last=sum;
        if (left==Width) left=x;
        right=x+w;
      }
    }
    if (!right) continue;
    int count=right-left;
    for (int row=0;row<h;row++)
      memcpy(strip+row*count,pixels+(y+row)*Width+left,count*sizeof(uint16_t));
    panel.setAddrWindow(left,y,count,h);
    panel.writePixels(strip,count*h);
  }
  first=false;
  panel.endWrite();
  digitalWrite(LCD_DC,idleLevel);
}
