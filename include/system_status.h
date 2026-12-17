#pragma once
#include "system_battery.h"
namespace SystemStatus {
constexpr int W=318,H=18,GAP=7;
                                                                                                                                       
                                                                           
constexpr int USB_X=7,PC_X=25,AP_X=50,KEYBOARD_X=83,WIFI_X=260,CLOCK_X=285;
struct Raster {uint16_t* p;void pixel(int x,int y,uint16_t c){if(x>=0&&x<W&&y>=0&&y<H)p[y*W+x]=c;}void fillRect(int x,int y,int w,int h,uint16_t c){for(int j=0;j<h;++j)for(int i=0;i<w;++i)pixel(x+i,y+j,c);}void drawRect(int x,int y,int w,int h,uint16_t c){fillRect(x,y,w,1,c);fillRect(x,y+h-1,w,1,c);fillRect(x,y,1,h,c);fillRect(x+w-1,y,1,h,c);}void drawLine(int x,int y,int xx,int yy,uint16_t c){int dx=xx-x,dy=yy-y,n=dx<0?-dx:dx,t=dy<0?-dy:dy;if(t>n)n=t;for(int i=0;i<=n;++i)pixel(n?x+dx*i/n:x,n?y+dy*i/n:y,c);}};
inline void text(Raster& g,int x,int y,const char* s,uint16_t c){for(int i=0;s[i];++i){auto p=SystemBattery::glyph(s[i]);for(int xx=0;xx<5;++xx)for(int yy=0;yy<7;++yy)if(p[xx]&(1<<yy))g.pixel(x+i*6+xx,y+yy,c);}}
struct Layout {int clock=CLOCK_X,wifi=WIFI_X,battery=0,ble=0,batteryFirst=0,batteryEnd=0;};
inline Layout layout(const uint16_t* battery,const char* clock){
 Layout result;int textFirst=1000,textLast=-1;
 for(int i=0;clock[i];++i){auto glyph=SystemBattery::glyph(clock[i]);for(int x=0;x<5;++x)if(glyph[x]){int col=i*6+x;if(col<textFirst)textFirst=col;if(col>textLast)textLast=col;}}
 if(textLast>=0){result.clock=313-textLast;result.wifi=result.clock+textFirst-GAP-18;}
 int first=SystemBattery::W,end=0;
 for(int y=0;y<SystemBattery::H;++y)for(int x=0;x<SystemBattery::W;++x)if(battery[y*SystemBattery::W+x]){if(x<first)first=x;if(x+1>end)end=x+1;}
 if(!end)first=0;result.batteryFirst=first;result.batteryEnd=end;
 result.battery=result.wifi-GAP-end;result.ble=result.battery+first-GAP-10;
 return result;
}
inline void render(uint16_t* out,uint16_t color,const uint16_t* battery,bool hideBattery,bool usb,bool pc,bool wifi,uint8_t bars,bool ble,const char* clock,uint32_t now,bool ap=false,uint8_t apClients=0,uint8_t keyboard=1){
 Raster g{out};g.fillRect(0,0,W,H,0);const Layout position=layout(battery,clock);
 const char* modes[]={"1","2","3"};const uint16_t modeColors[]={0xfe60,0x56bc,0xbcdf};if(keyboard>=1&&keyboard<=3)text(g,KEYBOARD_X,6,modes[keyboard-1],modeColors[keyboard-1]);
 if(usb){g.drawRect(USB_X,5,11,8,color);g.fillRect(USB_X+2,2,2,3,color);g.fillRect(USB_X+7,2,2,3,color);g.fillRect(USB_X+4,13,3,4,color);}
 if(pc){g.drawRect(PC_X,3,18,10,0xffff);g.fillRect(PC_X+7,13,3,2,0xffff);g.fillRect(PC_X+3,15,11,1,0xffff);}
 if(ap){const uint16_t c=apClients?0x07e0:color;g.drawRect(AP_X,11,18,6,c);g.fillRect(AP_X+3,13,2,2,c);g.fillRect(AP_X+7,13,2,2,c);g.drawLine(AP_X+8,5,AP_X+8,11,c);g.fillRect(AP_X+7,3,3,2,c);g.drawLine(AP_X+3,2,AP_X+1,5,c);g.drawLine(AP_X+13,2,AP_X+15,5,c);g.pixel(AP_X+3,7,c);g.pixel(AP_X+13,7,c);}
 if(!hideBattery)for(int y=0;y<SystemBattery::H;++y)for(int x=position.batteryFirst;x<position.batteryEnd;++x)g.pixel(position.battery+x,SystemBattery::Y-2+y,battery[y*SystemBattery::W+x]);
 for(unsigned i=0;i<4;++i){int h=3+i*3;g.fillRect(position.wifi+i*5,15-h,3,h,wifi&&i<bars?0x07e0:0x4208);}
 if(!wifi)g.drawLine(position.wifi,3,position.wifi+17,16,0xf800);
 if(ble&&(now/400)%2==0){g.drawLine(position.ble+4,2,position.ble+4,15,0x07ff);g.drawLine(position.ble+4,2,position.ble+9,6,0x07ff);g.drawLine(position.ble+9,6,position.ble,12,0x07ff);g.drawLine(position.ble,5,position.ble+9,11,0x07ff);g.drawLine(position.ble+9,11,position.ble+4,15,0x07ff);}
 text(g,position.clock,6,clock,color);
}
}
