#include "hardware.h"
#if CONFIG_IDF_TARGET_ESP32S3
void SystemTFT::panelSleep(bool enabled){
                                                                             
                                                                                
                                                                                 
 if(enabled){
  const bool wasOverlay=overlay;overlay=false;++nesting;
  TFT_eSPI::resetViewport();TFT_eSPI::fillRect(0,0,320,240,TFT_BLACK);
  --nesting;overlay=wasOverlay;
 }
}
#include <esp_heap_caps.h>
namespace {struct Guard{unsigned& depth;Guard(unsigned& d):depth(d){++depth;}~Guard(){--depth;}};}
bool SystemTFT::beginShadow(){
 if(shadowReady){shadow.resetViewport();shadow.fillSprite(0);return true;}
 if(!psramFound())return false;
 shadow.setAttribute(PSRAM_ENABLE,true);shadow.setColorDepth(16);
 shadowReady=shadow.createSprite(320,240)!=nullptr;
 if(shadowReady)shadow.fillSprite(0);return shadowReady;
}
void SystemTFT::syncShadow(){
 if(_vpOoB)shadow.setViewport(320,240,0,0);else{shadow.setViewport(_vpX,_vpY,_vpW-_vpX,_vpH-_vpY,false);shadow.setOrigin(_xDatum,_yDatum);}
 shadow.setTextFont(textfont);shadow.setTextSize(textsize);shadow.setTextColor(textcolor,textbgcolor);shadow.setTextWrap(false,false);
}
bool SystemTFT::beginOverlay(){return overlay=shadowReady;}
uint16_t SystemTFT::backgroundPixel(int x,int y){
 if(!shadowReady||x<0||x>=320||y<0||y>=240)return 0;
 auto* p=static_cast<uint16_t*>(shadow.getPointer());uint16_t v=p[y*320+x];return uint16_t((v>>8)|(v<<8));
}
void SystemTFT::copyBackgroundStripe(int y,int rows,uint16_t* out){if(!out||!shadowReady||y<0||rows<1||y+rows>240)return;auto* p=static_cast<uint16_t*>(shadow.getPointer())+y*320;for(int i=0;i<rows*320;++i){uint16_t v=p[i];out[i]=uint16_t((v>>8)|(v<<8));}}
void SystemTFT::raw(int x,int y,int w,int h,uint16_t* p){
 const int32_t saved[]={_xDatum,_yDatum,_xWidth,_yHeight,_vpX,_vpY,_vpW,_vpH};const bool datum=_vpDatum,oob=_vpOoB,swap=getSwapBytes();
 resetViewport();setSwapBytes(true);{Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p);}setSwapBytes(swap);
 _xDatum=saved[0];_yDatum=saved[1];_xWidth=saved[2];_yHeight=saved[3];_vpX=saved[4];_vpY=saved[5];_vpW=saved[6];_vpH=saved[7];_vpDatum=datum;_vpOoB=oob;
}
void SystemTFT::drawSystemPixels(int x,int y,int w,int h,uint16_t* p){
 if(shadowReady){shadow.resetViewport();shadow.setSwapBytes(true);shadow.pushImage(x,y,w,h,p);}
 if(!overlay)raw(x,y,w,h,p);
}
void SystemTFT::endOverlay(){
 if(!overlay)return;overlay=false;uint16_t row[320];
 for(int y=0;y<240;++y){for(int x=0;x<320;++x)row[x]=backgroundPixel(x,y);raw(0,y,320,1,row);}
}
void SystemTFT::drawPixel(int32_t x,int32_t y,uint32_t c){if(!nesting&&shadowReady){syncShadow();shadow.drawPixel(x,y,c);}if(!overlay){Guard g(nesting);TFT_eSPI::drawPixel(x,y,c);}}
void SystemTFT::drawFastHLine(int32_t x,int32_t y,int32_t w,uint32_t c){if(!nesting&&shadowReady){syncShadow();shadow.drawFastHLine(x,y,w,c);}if(!overlay){Guard g(nesting);TFT_eSPI::drawFastHLine(x,y,w,c);}}
void SystemTFT::drawFastVLine(int32_t x,int32_t y,int32_t h,uint32_t c){if(!nesting&&shadowReady){syncShadow();shadow.drawFastVLine(x,y,h,c);}if(!overlay){Guard g(nesting);TFT_eSPI::drawFastVLine(x,y,h,c);}}
void SystemTFT::fillRect(int32_t x,int32_t y,int32_t w,int32_t h,uint32_t c){if(!nesting&&shadowReady){syncShadow();shadow.fillRect(x,y,w,h,c);}if(!overlay){Guard g(nesting);TFT_eSPI::fillRect(x,y,w,h,c);}}
void SystemTFT::drawChar(int32_t x,int32_t y,uint16_t c,uint32_t fg,uint32_t bg,uint8_t size){if(!nesting&&shadowReady){syncShadow();shadow.drawChar(x,y,c,fg,bg,size);}if(!overlay){Guard g(nesting);TFT_eSPI::drawChar(x,y,c,fg,bg,size);}}
int16_t SystemTFT::drawChar(uint16_t c,int32_t x,int32_t y,uint8_t font){
 int16_t width=0;if(!nesting&&shadowReady){syncShadow();width=shadow.drawChar(c,x,y,font);}if(!overlay){Guard g(nesting);width=TFT_eSPI::drawChar(c,x,y,font);}return width;
}
int16_t SystemTFT::drawChar(uint16_t c,int32_t x,int32_t y){return drawChar(c,x,y,textfont);}
void SystemTFT::capture16(int32_t x,int32_t y,int32_t w,int32_t h,const uint16_t* p,bool transparent,uint16_t key){
 if(nesting||!shadowReady||!p||w<1||h<1)return;syncShadow();
 if(!transparent){shadow.setSwapBytes(getSwapBytes());shadow.pushImage(x,y,w,h,const_cast<uint16_t*>(p));return;}
 for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint16_t c=p[yy*w+xx];if(!getSwapBytes())c=(c>>8)|(c<<8);if(c!=key)shadow.drawPixel(x+xx,y+yy,c);}
}
void SystemTFT::capture8(int32_t x,int32_t y,int32_t w,int32_t h,const uint8_t* p,bool bpp8,uint16_t* palette,bool transparent,uint8_t key){
 if(nesting||!shadowReady||!p||w<1||h<1)return;syncShadow();
 const int stride=bpp8?w:palette?(w+1)/2:(w+7)/8;const uint8_t blue[]={0,11,21,31};
 for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint8_t v=bpp8?p[yy*stride+xx]:palette?((p[yy*stride+xx/2]>>(xx%2?0:4))&15):((p[yy*stride+xx/8]>>(7-xx%8))&1);
  if(transparent&&v==key)continue;uint16_t c;
  if(bpp8){const uint8_t high=((v&0x1c)>>2)|((v&0xc0)>>3)|(v&0xe0);const uint8_t low=((v&0x1c)<<3)|blue[v&3];c=uint16_t(high)<<8|low;}
  else c=palette?palette[v]:v?bitmap_fg:bitmap_bg;shadow.drawPixel(x+xx,y+yy,c);
 }
}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* p){capture16(x,y,w,h,p);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint16_t* p){capture16(x,y,w,h,p);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* p,uint16_t key){capture16(x,y,w,h,p,true,key);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p,key);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint16_t* p,uint16_t key){capture16(x,y,w,h,p,true,key);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p,key);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint8_t* p,bool b,uint16_t* m){capture8(x,y,w,h,p,b,m);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p,b,m);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint8_t* p,bool b,uint16_t* m){capture8(x,y,w,h,p,b,m);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p,b,m);}}
void SystemTFT::pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint8_t* p,uint8_t key,bool b,uint16_t* m){capture8(x,y,w,h,p,b,m,true,key);if(!overlay){Guard g(nesting);TFT_eSPI::pushImage(x,y,w,h,p,key,b,m);}}
#endif
