#include "hardware.h"
#include <cstdio>
namespace SystemUI {void invalidate(){}}
int main(){
 SystemTFT t;assert(t.beginShadow());t.fillScreen(0xf81f);assert(t.backgroundPixel(0,0)==0xf81f);
 t.setViewport(10,20,30,40,false);t.drawPixel(5,5,0);assert(t.backgroundPixel(5,5)==0xf81f);t.drawPixel(12,22,0x001f);assert(t.backgroundPixel(12,22)==0x001f);
 uint16_t systemPixel=0x1234;t.drawSystemPixels(200,5,1,1,&systemPixel);t.drawPixel(5,5,0);assert(t.backgroundPixel(5,5)==0xf81f);
 t.setViewport(10,20,30,40,true);t.drawPixel(2,2,0xffff);assert(t.backgroundPixel(12,22)==0xffff);t.resetViewport();
 TFT_eSPI* base=&t;uint8_t indexed[]={0x12,0x34};uint16_t palette[16]={0,0x07e0,0x001f,0xf800,0xffff};
 base->pushImage(0,0,4,1,indexed,false,palette);assert(t.backgroundPixel(0,0)==0x07e0&&t.backgroundPixel(1,0)==0x001f&&t.backgroundPixel(3,0)==0xffff);
 uint16_t p=0x1234;t.setSwapBytes(true);base->pushImage(10,10,1,1,&p);assert(t.backgroundPixel(10,10)==0x1234);p=0x3412;t.setSwapBytes(false);base->pushImage(11,10,1,1,&p);assert(t.backgroundPixel(11,10)==0x1234);
 auto before=physical;unsigned writes=physicalWrites;assert(t.beginOverlay());t.fillRect(0,0,4,4,0x07e0);assert(physicalWrites==writes&&physical==before&&t.backgroundPixel(2,2)==0x07e0);
 uint16_t composited=0xffff;t.drawOverlayPixels(0,0,1,1,&composited);assert(physical[0]==0xffff&&t.backgroundPixel(0,0)==0x07e0);
 t.endOverlay();for(int y=0;y<240;++y)for(int x=0;x<320;++x)assert(physical[y*320+x]==t.backgroundPixel(x,y));
 uint16_t stripe[320*8];t.copyBackgroundStripe(7,8,stripe);for(int i=0;i<320*8;++i)assert(stripe[i]==t.backgroundPixel(i%320,7+i/320));
 psramAvailable=false;SystemTFT unavailable;assert(!unavailable.beginShadow()&&!unavailable.beginOverlay());
 const uint16_t kept=t.backgroundPixel(0,0);t.panelSleep(true);assert(panelCommands.empty()&&t.backgroundPixel(0,0)==kept);
 for(auto pixel:physical)assert(pixel==0);
 t.panelSleep(false);assert(panelCommands.empty()&&panelDelay==0&&t.backgroundPixel(0,0)==kept);
 puts("PASS FPC4 software blank: black physical frame, original background retained, no white-producing DISPOFF/SLPIN, no claim of power disconnection");
 puts("PASS actual SystemTFT: base-pointer sprite dispatch, 4bit palette,16bit endian, clipped/datum drawing, system-region state preservation, overlay suppresses writes, background survives and restores exactly, no-PSRAM skip");
}
