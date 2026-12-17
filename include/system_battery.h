#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "charging_icon.h"
                                                                               
                                                                                  
namespace SystemBattery {
constexpr int X=153,Y=3,W=84,H=16;
struct Snapshot {bool valid=false,chargerValid=false,charging=false,full=false;uint8_t percent=0;Snapshot(bool v=false,bool cv=false,bool c=false,bool f=false,uint8_t p=0):valid(v),chargerValid(cv),charging(c),full(f),percent(p){} };
struct Raster {
 uint16_t* p;
 void pixel(int x,int y,uint16_t c){if(x>=0&&x<W&&y>=0&&y<H)p[y*W+x]=c;}
 void fillRect(int x,int y,int w,int h,uint16_t c){for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)pixel(xx,yy,c);}
 void drawRect(int x,int y,int w,int h,uint16_t c){fillRect(x,y,w,1,c);fillRect(x,y+h-1,w,1,c);fillRect(x,y,1,h,c);fillRect(x+w-1,y,1,h,c);}
 void drawLine(int x,int y,int xx,int yy,uint16_t c){int dx=xx-x,dy=yy-y,n=dx<0?-dx:dx,ay=dy<0?-dy:dy;if(ay>n)n=ay;for(int i=0;i<=n;++i)pixel(n?x+dx*i/n:x,n?y+dy*i/n:y,c);}
};
inline const uint8_t* glyph(char c){
 static const char keys[]="0123456789%-?CHGFUL :.";
 static const uint8_t data[][5]={{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},{35,19,8,100,98},{8,8,8,8,8},{2,1,81,9,6},{62,65,65,65,34},{127,8,8,8,127},{62,65,73,73,122},{127,9,9,9,1},{63,64,64,64,63},{127,64,64,64,64},{0,0,0,0,0},{0,54,54,0,0},{0,96,96,0,0}};
 const char* at=strchr(keys,c);return data[at?at-keys:12];
}
inline bool animated(const Snapshot& s){return ChargingIcon::active(s.valid,s.chargerValid,s.charging,s.full);}
inline void render(uint16_t* pixels,const Snapshot& s,uint16_t foreground,uint32_t now){
 Raster g{pixels};g.fillRect(0,0,W,H,0);
 char label[12];if(s.valid)snprintf(label,sizeof(label),"%u%% %s",unsigned(s.percent>100?100:s.percent),s.chargerValid?(s.full?"FULL":s.charging?"CHG":""):"");else strcpy(label,"--%");
 int textEnd=0;
 for(int i=0;label[i];++i){const auto* shape=glyph(label[i]);for(int x=0;x<5;++x)if(shape[x]){if(i*6+x+1>textEnd)textEnd=i*6+x+1;for(int y=0;y<7;++y)if(shape[x]&(1<<y))g.pixel(i*6+x,5+y,foreground);}}
                                                                                  
 ChargingIcon::draw(g,textEnd+7,3,18,9,s.valid&&s.percent<20?uint16_t(0xf800):animated(s)?ChargingIcon::GREEN:foreground,s.valid,s.percent,animated(s),now);
}
}
