#pragma once
#include "system_battery.h"
                                                                           
namespace LidOLEDRaster {
struct Surface {
 uint8_t* bytes;
 void pixel(int x,int y){if(x>=0&&x<128&&y>=0&&y<32)bytes[(y/8)*128+x]|=uint8_t(1u<<(y%8));}
 void line(int x,int y,int xx,int yy){int dx=xx-x,dy=yy-y,n=dx<0?-dx:dx,a=dy<0?-dy:dy;if(a>n)n=a;for(int i=0;i<=n;++i)pixel(n?x+dx*i/n:x,n?y+dy*i/n:y);}
 void rect(int x,int y,int w,int h){line(x,y,x+w-1,y);line(x,y+h-1,x+w-1,y+h-1);line(x,y,x,y+h-1);line(x+w-1,y,x+w-1,y+h-1);}
 void fill(int x,int y,int w,int h){for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)pixel(xx,yy);}
 void text(int x,int y,const char* label,int scale=1){
  for(int i=0;label[i];++i){const auto* glyph=SystemBattery::glyph(label[i]=='O'?'0':label[i]);for(int xx=0;xx<5;++xx)for(int yy=0;yy<7;++yy)if(glyph[xx]&(1u<<yy))fill(x+i*6*scale+xx*scale,y+yy*scale,scale,scale);}
 }
};
inline void render(uint8_t* bytes,const char* clock,const char* date,bool batteryValid,uint8_t percent){
 memset(bytes,0,512);Surface s{bytes};s.text(0,1,clock,2);s.text(0,24,date);
 s.rect(106,1,20,12);s.line(107,12,124,1);s.line(115,13,115,16);s.line(110,16,120,16);s.text(106,18,"OFF");
 s.rect(70,24,13,7);s.fill(83,26,2,3);if(percent>100)percent=100;if(batteryValid)s.fill(72,26,9*percent/100,3);
 char battery[8];if(batteryValid)snprintf(battery,sizeof(battery),"%u%%",unsigned(percent));else strcpy(battery,"--%");s.text(88,25,battery);
}
}
