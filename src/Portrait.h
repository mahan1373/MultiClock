#pragma once
#include <Adafruit_GFX.h>
#include "Lcd.h"

namespace UI {
using Color=uint16_t;
constexpr Color rgb(uint32_t c) {
  return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);
}
struct Palette {
  Color bg,ink,muted,tile,mint,blue,gold,orange,track;
};
extern Palette p;
extern GFXcanvas16 screen;
void theme(bool night);
enum Align {Left,Center,Right};
void text(int x,int baseline,int height,const char* s,Color color,Align align=Center,int limit=118);
void bell(int x,int y,int radius,Color color);
void wifi(int x,int y,int scale,Color color);
void sun(int x,int y,int r);
void moon(int x,int y,int r,Color bg);
void cloud(int x,int y,int r);
void landscape(bool night);
void bullion();
void ray(int x,int y,float tick,int from,int to,Color color,int width=1);
}
