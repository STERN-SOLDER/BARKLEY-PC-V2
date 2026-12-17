#pragma once
#include "video_launch_assets.h"
#include "sleep_raster.h"
namespace VideoLaunchRaster {
struct Model {uint8_t percent=0;uint32_t elapsed=0;SystemBattery::Snapshot battery;};
                                                                                
inline uint8_t milestone(const char* phase,uint8_t percent){
 if(percent>100)percent=100;
 if(!strcmp(phase,"Checking SD file"))return percent*40/100;
 if(!strcmp(phase,"Checking app slot"))return 40+percent*40/100;
 if(!strcmp(phase,"Installing to app1"))return 80+percent*18/100;
 if(!strcmp(phase,"Verifying ESP image"))return 99;
 if(!strcmp(phase,"Starting application"))return 100;
 return 0;
}
inline void render(WheelRaster::Surface s,const Model& m){
 using namespace WheelRaster;
                                                                           
 uint16_t referenceRow[320];
 for(int y=s.y0;y<s.y0+s.rows;++y){VideoLaunchAssets::reference.decode(y,referenceRow);for(int x=0;x<320;++x){uint16_t c=referenceRow[x];if((x>=269&&y<20)||(x>=102&&x<128&&y>=176&&y<191)||(y>=192&&y<232))c=0;s.put(x,y,c);}}
 if(s.y0<20){
  SleepRaster::batteryOutline(s,VideoLaunchAssets::reference,referenceRow);
  unsigned fill=m.battery.valid?16*unsigned(clamp(m.battery.percent,0,100))/100:0;
  for(int y=8;y<14;++y)for(unsigned x=0;x<fill;++x)s.put(297+x,y,0x97e0);
  char label[8];if(m.battery.valid)snprintf(label,sizeof(label),"%u%%",unsigned(clamp(m.battery.percent,0,100)));else strcpy(label,"--%");
  const int h=9,w=textWidth(label,h);text(s,label,289-w/2,7,h,25,0x97e0);
 }
 if(s.y0+s.rows>176){
  char value[8];snprintf(value,sizeof(value),"%u%%",unsigned(m.percent));SleepRaster::leftText(s,value,103,178,12,30,0xdda2);
  const int boundaryQ8=int(uint32_t(m.percent)*320*256/100);
  for(int i=0;i<22;++i)for(int y=0;y<32;++y)for(int x=0;x<11;++x){int xx=(i*320+11)/22+x;int mask=GBALoadAssets::capsule[y*9+x*9/11];
   int edge=clamp((xx+3)*255/20,0,255);int right=clamp((323-xx)*255/25,0,255);mask=mask*(edge<right?edge:right)/255;
   int fill=m.percent==0?0:m.percent>=100?255:clamp((boundaryQ8-xx*256)*255/(3*256),0,255);
   s.put(xx,196+y,mix(0,mix(0x630c,SleepRaster::rainbow(xx,m.elapsed),fill),mask));
  }
                                                                                 
  for(int y=s.y0<190?190:s.y0;y<s.y0+s.rows&&y<232;++y){VideoLaunchAssets::reference.decode(y,referenceRow);for(int x=0;x<320;++x){int a=VideoLaunchAssets::catFront[(y-190)*320+x];if(a)s.put(x,y,mix(s.get(x,y),referenceRow[x],a));}}
 }
}
}
