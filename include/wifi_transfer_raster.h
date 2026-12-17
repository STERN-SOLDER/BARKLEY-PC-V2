#pragma once
#include "wifi_assets.h"
#include "sleep_raster.h"
#include "styled_qr.h"
namespace WiFiTransferRaster {
enum class State:uint8_t {Idle,Receiving,Checking,Saved,Failed};
struct Model {bool connected=false;State state=State::Idle;uint8_t percent=0;uint32_t time=0;const char* ssid="";const char* password="";SystemBattery::Snapshot battery;};
inline void battery(WheelRaster::Surface& s,const Model& m,uint16_t* row){
 using namespace WheelRaster;for(int y=0;y<22;++y)for(int x=269;x<320;++x)s.put(x,y,0);
                                                                     
 SleepRaster::batteryOutline(s,WiFiAssets::qrReference,row);
 int fill=m.battery.valid?16*clamp(m.battery.percent,0,100)/100:0;for(int y=8;y<14;++y)for(int x=0;x<fill;++x)s.put(297+x,y,0x97e0);
 char label[8];if(m.battery.valid)snprintf(label,sizeof(label),"%u%%",unsigned(clamp(m.battery.percent,0,100)));else strcpy(label,"--%");int w=textWidth(label,9);text(s,label,289-w/2,7,9,25,0x97e0);
}
inline void passwordText(WheelRaster::Surface& s,const char* text,int x,int y){
 for(unsigned i=0;text[i]&&i<12;++i){unsigned code=uint8_t(text[i]);if(code<32||code>126)code='?';for(int yy=0;yy<12;++yy)for(int xx=0;xx<7;++xx){int a=WiFiAssets::passwordFont[(code-32)*84+yy*7+xx];if(a)s.put(x+i*7+xx,y+yy,WheelRaster::mix(s.get(x+i*7+xx,y+yy),0xdda2,a));}}
}
inline void render(WheelRaster::Surface s,const Model& m,QRCode* qr=nullptr){
 using namespace WheelRaster;
 uint16_t row[320];
 const auto& image=m.connected?WiFiAssets::connectedBase:WiFiAssets::qrReference;
 for(int y=s.y0;y<s.y0+s.rows;++y){
  image.decode(y,row);
  for(int x=0;x<320;++x)s.put(x,y,row[x]);
 }
 if(!m.connected){
                                                                      
  for(int y=143;y<160;++y)for(int x=0;x<98;++x)s.put(x,y,0);
  for(int y=177;y<201;++y)for(int x=0;x<98;++x)s.put(x,y,0);
  SleepRaster::leftText(s,m.ssid,2,144,12,94,0xdda2);
  char half[13]={};strncpy(half,m.password,12);passwordText(s,half,2,178);passwordText(s,strlen(m.password)>12?m.password+12:"",2,190);
  if(qr)StyledQR::render(s,*qr);
 }else if(s.y0+s.rows>136){
  uint16_t glowColor=m.state==State::Saved?0x1fe0:0xf808;
  for(int y=s.y0<136?136:s.y0;y<s.y0+s.rows;++y)for(int x=0;x<320;++x){int a=WiFiAssets::glow[(y-136)*320+x];if(a)s.put(x,y,mix(s.get(x,y),glowColor,a));}
                                                                               
  for(int y=s.y0<156?156:s.y0;y<s.y0+s.rows;++y)for(int x=0;x<320;++x){int a=WiFiAssets::beam[(y-156)*320+x];if(a){uint16_t color=SleepRaster::rainbow(y*2,m.time);s.put(x,y,mix(s.get(x,y),color,a));}}
  SleepRaster::leftText(s,"FILE",5,181,14,94,0x5a61);
  char value[8];snprintf(value,sizeof(value),"%u%%",unsigned(m.percent));SleepRaster::leftText(s,value,3,200,36,99,0xbd21);
  const char* label=m.state==State::Saved?"UPLOADED":m.state==State::Receiving?"UPLOADING":m.state==State::Checking?"VERIFYING":m.state==State::Failed?"FAILED":"WAITING";
  SleepRaster::leftText(s,label,216,223,14,102,0x5a61);
 }
 if(s.y0<22)battery(s,m,row);
}
}
