#include "system_status.h"
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
 using namespace SystemStatus;static_assert(USB_X==7,"USB remains screenx8");
 uint16_t battery[SystemBattery::W*SystemBattery::H];SystemBattery::render(battery,{true,true,true,false,75},0xfe60,1000);
 std::vector<uint16_t> guarded(W*H+2,0);guarded.front()=0x1234;guarded.back()=0xabcd;auto p=guarded.data()+1;
 render(p,0xfe60,battery,false,true,true,true,4,true,"12:34",0,true,0);assert(p[11*W+AP_X]==0xfe60&&p[5*W+USB_X]==0xfe60);
 render(p,0xfe60,battery,false,true,true,true,4,true,"12:34",0,true,1);assert(p[11*W+AP_X]==0x07e0);
 for(unsigned soc=0;soc<=100;++soc)for(unsigned flags=0;flags<16;++flags)for(const char* time:{"00:00","11:11","12:34","23:59","--:--"}){
  SystemBattery::Snapshot snap(flags&1,flags&2,flags&4,flags&8,soc);SystemBattery::render(battery,snap,0xfe60,1000);const auto pos=layout(battery,time);
  render(p,0xfe60,battery,false,false,false,true,4,true,time,0);
  int clockFirst=W,clockLast=-1;for(int y=0;y<H;++y)for(int x=pos.clock;x<W;++x)if(p[y*W+x]){if(x<clockFirst)clockFirst=x;if(x>clockLast)clockLast=x;}
  assert(319-(clockLast+1)-1==4);                                   
  assert(clockFirst-(pos.wifi+18)==7);
  int edge=-1;for(int y=0;y<H;++y)for(int x=pos.battery+pos.batteryFirst;x<pos.wifi;++x)if(p[y*W+x]&&x>edge)edge=x;assert(pos.wifi-edge-1==7);
  assert(pos.battery+pos.batteryFirst-(pos.ble+10)==7);
                                                                             
  assert(battery[6*SystemBattery::W+pos.batteryEnd-1]);
  for(int y=0;y<H;++y){for(int x=edge+1;x<pos.wifi;++x)assert(!p[y*W+x]);for(int x=pos.wifi+18;x<clockFirst;++x)assert(!p[y*W+x]);}
  render(p,0xfe60,battery,false,false,false,true,4,false,time,0);for(int y=0;y<H;++y)for(int x=pos.ble;x<pos.ble+10;++x)assert(!p[y*W+x]);
  render(p,0xfe60,battery,true,false,false,true,4,false,time,0);for(int y=0;y<H;++y)for(int x=pos.battery;x<pos.wifi;++x)assert(!p[y*W+x]);
 }
 assert(guarded.front()==0x1234&&guarded.back()==0xabcd);
 puts("PASS actual raster0..100%/16 charger states/5 clock shapes: clock4px frame margin, WiFi7px from clock ink, battery GRAPHIC7px from WiFi, percentage before graphic, BLE7px left of charge group and absent when inactive; unchanged USB and no stale transfer pixels");
}
