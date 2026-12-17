#pragma once
#include "sleep_assets.h"
#include "wheel_raster.h"
#include "gba_loading_assets.h"
#include "system_battery.h"
namespace SleepRaster {
constexpr uint32_t DURATION=2500,FRAME_MS=33,HUE_CYCLE_MS=16000;
struct Model {uint32_t elapsed=0;SystemBattery::Snapshot battery;};
inline uint16_t rainbow(int x,uint32_t elapsed){
 unsigned phase=unsigned(x)*64*256/320+uint32_t(uint64_t(elapsed)*64*256/HUE_CYCLE_MS);
 unsigned index=(phase>>8)&63;return WheelRaster::mix(GBALoadAssets::rainbow[index],GBALoadAssets::rainbow[(index+1)&63],phase&255);
}
inline void leftText(WheelRaster::Surface& s,const char* text,int x,int top,int h,int maxWidth,uint16_t color){
 int w=WheelRaster::textWidth(text,h);if(w>maxWidth){h=h*maxWidth/w;if(h<6)h=6;w=WheelRaster::textWidth(text,h);}
 WheelRaster::text(s,text,x+w/2,top,h,maxWidth,color);
}
inline void batteryOutline(WheelRaster::Surface s,const PackedRows::Image<uint16_t>& image,uint16_t* row){
 for(int y=s.y0>5?s.y0:5;y<18&&y<s.y0+s.rows;++y){
  image.decode(y,row);
  for(int x=294;x<319;++x)if(!(x>=297&&x<313&&y>=8&&y<14))s.put(x,y,row[x]);
 }
}
inline void render(WheelRaster::Surface s,const Model& m){
 using namespace WheelRaster;
 uint16_t referenceRow[320];
 for(int y=s.y0;y<s.y0+s.rows;++y){SleepAssets::reference.decode(y,referenceRow);for(int x=0;x<320;++x){uint16_t c=referenceRow[x];if((x>=263&&y<24)||(x>=86&&x<123&&y>=174&&y<188)||(y>=188&&y<228))c=0;s.put(x,y,c);}}
 uint32_t elapsed=m.elapsed>DURATION?DURATION:m.elapsed;
 if(s.y0<24){
                                                                           
  SleepRaster::batteryOutline(s,SleepAssets::reference,referenceRow);
  unsigned fill=m.battery.valid?16*unsigned(m.battery.percent>100?100:m.battery.percent)/100:0;
  for(int y=8;y<14;++y)for(unsigned x=0;x<fill;++x)s.put(297+x,y,0x97e0);
  char label[8];if(m.battery.valid)snprintf(label,sizeof(label),"%u%%",unsigned(m.battery.percent>100?100:m.battery.percent));else strcpy(label,"--%");
  const int h=11,w=textWidth(label,h);text(s,label,289-w/2,3,h,31,0x97e0);
 }
 if(s.y0+s.rows>174){
  char percent[8];snprintf(percent,sizeof(percent),"%u%%",unsigned(elapsed*100/DURATION));leftText(s,percent,87,176,13,34,0xdda2);
  const int boundaryQ8=6*256+int(uint64_t(elapsed)*308*256/DURATION);
  for(int i=0;i<24;++i)for(int y=0;y<32;++y)for(int x=0;x<9;++x){int xx=6+i*13+x;int mask=GBALoadAssets::capsule[y*9+x];if(i==0||i==23)mask=mask*145/255;
   int fill=elapsed==0?0:elapsed==DURATION?255:clamp((boundaryQ8-xx*256)*255/(3*256),0,255);
   s.put(xx,190+y,mix(0,mix(0x630c,rainbow(xx,elapsed),fill),mask));
  }
                                                                           
                                                                        
  for(int y=s.y0<174?174:s.y0;y<s.y0+s.rows&&y<228;++y){SleepAssets::reference.decode(y,referenceRow);for(int x=0;x<320;++x){int alpha=SleepAssets::catFront[(y-174)*320+x];if(alpha)s.put(x,y,mix(s.get(x,y),referenceRow[x],alpha));}}
 }
}
}
