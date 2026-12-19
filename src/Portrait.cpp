#include "Portrait.h"
#include <Fonts/FreeSansBold24pt7b.h>
#include <math.h>

namespace UI {
GFXcanvas16 screen(Lcd::Width,Lcd::Height);
Palette p;
void theme(bool night) {
  p=night?Palette{rgb(0x0b1726),rgb(0xf4f8ff),rgb(0xa5b8ce),rgb(0x17283c),rgb(0x68f4d0),
                  rgb(0x87bdff),rgb(0xffcd72),rgb(0xff916a),rgb(0x3b536b)}:
          Palette{rgb(0xeff5fb),rgb(0x102334),rgb(0x475e71),rgb(0xdce9f2),rgb(0x007361),
                  rgb(0x215cb1),rgb(0x905408),rgb(0xbe3d26),rgb(0x9bb3c7)};
  screen.fillScreen(p.bg);
}

static Color blend(Color bg,Color fg,int a) {
  int b=32-a;
  return (((bg&0xf81f)*b+(fg&0xf81f)*a)>>5 & 0xf81f) |
         (((bg&0x07e0)*b+(fg&0x07e0)*a)>>5 & 0x07e0);
}
static const GFXglyph& glyph(char ch) {
  return FreeSansBold24pt7bGlyphs[(ch>=32 && ch<=126?ch:'?')-32];
}
// Downsample the 34-pixel capitals with area coverage directly into RGB565.
void text(int x,int baseline,int h,const char* s,Color color,Align align,int limit) {
  int units=0;
  for (auto t=s;*t;t++) units+=glyph(*t).xAdvance;
  if (!units) return;
  if (units*h>limit*34) h=limit*34/units;
  if (h<1) return;
  int width=(units*h+17)/34;
  x-=align==Center?width/2:align==Right?width:0;
  int pen=0;
  for (;*s;s++) {
    auto& g=glyph(*s);
    int ox=x+((pen+g.xOffset)*h+17)/34;
    int oy=baseline+(g.yOffset*h-17)/34;
    pen+=g.xAdvance;
    int w=(g.width*h+17)/34, rows=(g.height*h+17)/34;
    for(int j=0;j<rows;j++) {
      int y0=j*g.height/rows,y1=(j+1)*g.height/rows;
      for(int i=0;i<w;i++) {
        int x0=i*g.width/w,x1=(i+1)*g.width/w,n=0;
        for(int v=y0;v<y1;v++) for(int u=x0;u<x1;u++) {
          int bit=v*g.width+u;
          if(FreeSansBold24pt7bBitmaps[g.bitmapOffset+bit/8] & (128>>(bit%8))) n++;
        }
        if(!n) continue;
        int a=32*n/((x1-x0)*(y1-y0));
        screen.drawPixel(ox+i,oy+j,blend(screen.getPixel(ox+i,oy+j),color,a));
      }
    }
  }
}

void ray(int x,int y,float tick,int from,int to,Color color,int width) {
  float angle=tick*PI/30;
  float dx=sin(angle),dy=-cos(angle);
  for(int i=0;i<width;i++) {
    int u=x+(fabs(dx)<fabs(dy)?i-width/2:0);
    int v=y+(fabs(dx)>=fabs(dy)?i-width/2:0);
    screen.drawLine(u+round(dx*from),v+round(dy*from),u+round(dx*to),v+round(dy*to),color);
  }
}
void bell(int x,int y,int r,Color c) {
  screen.fillCircle(x,y-r/3,r,c);
  screen.fillRect(x-r,y-r/3,2*r+1,r+r/3,c);
  screen.fillRoundRect(x-r-2,y+r,2*r+5,r/4+1,1,c);
  screen.fillCircle(x,y+r+r/2+1,r/4,c);
}
void wifi(int x,int y,int s,Color c) {
  for(int j=1;j<=3;j++) for(int i=-j*s;i<=j*s;i++) {
    int v=y-2*s*j+i*i/(j*s*2);
    screen.drawFastVLine(x+i,v,s,c);
  }
  screen.fillCircle(x,y,s-1,c);
}
void sun(int x,int y,int r) {
  for(int i=0;i<60;i+=5) ray(x,y,i,r+2,r+r/2+1,rgb(0xffad29),r>8?2:1);
  screen.fillCircle(x,y,r,rgb(0xffad29));
  screen.fillCircle(x-r/6,y-r/6,r*3/4,rgb(0xffda73));
}
void moon(int x,int y,int r,Color bg) {
  screen.fillCircle(x,y,r,p.blue);
  screen.fillCircle(x+r/2,y-r/3,r-1,bg);
}
void cloud(int x,int y,int r) {
  screen.fillCircle(x-r,y,r*2/3,rgb(0xbbd8fe));
  screen.fillCircle(x-r/4,y-r/2,r,rgb(0xf8fbff));
  screen.fillCircle(x+r*2/3,y-r/4,r*4/5,rgb(0xe2efff));
  screen.fillRoundRect(x-r*3/2,y-r/4,3*r,r,r/2,rgb(0xc9dffc));
}
void landscape(bool night) {
  if(night) {
    for(int i=0;i<17;i++) screen.drawPixel(3+i*37%122,54+i*13%21,p.muted);
    moon(98,66,10,p.bg);
  } else sun(98,66,9);
  Color far=night?rgb(0x254a69):rgb(0xadcae6);
  Color mid=night?rgb(0x196276):rgb(0x72b3bd);
  Color near=night?rgb(0x13465a):rgb(0x378495);
  screen.fillTriangle(-15,91,20,67,61,91,far);
  screen.fillTriangle(10,91,53,57,99,91,far);
  screen.fillTriangle(75,91,117,65,155,91,far);
  screen.fillTriangle(38,69,53,57,68,68,rgb(0xd4efff));
  screen.fillTriangle(42,70,53,64,69,70,far);
  screen.fillTriangle(-31,92,25,76,80,92,mid);
  screen.fillTriangle(25,92,74,71,130,92,mid);
  screen.fillTriangle(69,92,119,76,154,92,mid);
  screen.fillTriangle(0,78,92,94,0,94,near);
  screen.fillTriangle(128,80,128,95,34,95,near);
  for(int x=0;x<128;x++) {
    int y=95-abs(64-x)/7;
    screen.drawFastVLine(x,y,97-y,p.bg);
    if(x%5==0) screen.fillTriangle(x-4,y+2,x,y-3-x*7%8,x+4,y+2,p.bg);
  }
}
void bullion() {
  auto bar=[](int x,int y) {
    Color top=rgb(0xffe4a0),side=rgb(0xb57820),front=rgb(0xe7a235);
    screen.fillTriangle(x-22,y+4,x-17,y-6,x-5,y+9,front);
    screen.fillTriangle(x-17,y-6,x-5,y-1,x-5,y+9,front);
    screen.fillTriangle(x-5,y-1,x+18,y-8,x+22,y+2,side);
    screen.fillTriangle(x-5,y-1,x+22,y+2,x-5,y+9,side);
    screen.fillTriangle(x-17,y-6,x+8,y-12,x+18,y-8,top);
    screen.fillTriangle(x-17,y-6,x+18,y-8,x-5,y-1,top);
    screen.drawLine(x-5,y-1,x+18,y-8,rgb(0xfff4ce));
  };
  bar(78,55);bar(46,62);bar(62,43);
}
}
