#pragma once
#include <TFT_eSPI.h>
#include "system_ui.h"
#if CONFIG_IDF_TARGET_ESP32S3
class SystemTFT : public TFT_eSPI {
 TFT_eSprite shadow{this};bool shadowReady=false,overlay=false;unsigned nesting=0;
 void syncShadow();void capture16(int32_t,int32_t,int32_t,int32_t,const uint16_t*,bool=false,uint16_t=0);
 void capture8(int32_t,int32_t,int32_t,int32_t,const uint8_t*,bool,uint16_t*,bool=false,uint8_t=0);
 void raw(int,int,int,int,uint16_t*);
public:
 void panelSleep(bool enabled);                                                          
 using TFT_eSPI::drawPixel;
 void cancelOverlay(){overlay=false;}
 bool beginShadow();bool beginOverlay();void endOverlay();uint16_t backgroundPixel(int x,int y);
 void copyBackgroundStripe(int y,int rows,uint16_t* out);
 void drawOverlayPixels(int x,int y,int w,int h,uint16_t* pixels){raw(x,y,w,h,pixels);}
 void fillScreen(uint32_t color){TFT_eSPI::fillScreen(color);SystemUI::invalidate();}
 void drawSystemPixels(int x,int y,int w,int h,uint16_t* pixels);
                                                                             
 void pushGamePixels(int x,int y,int w,int h,uint16_t* pixels){raw(x,y,w,h,pixels);}
 void drawPixel(int32_t,int32_t,uint32_t) override;
 void drawFastHLine(int32_t,int32_t,int32_t,uint32_t) override;
 void drawFastVLine(int32_t,int32_t,int32_t,uint32_t) override;
 void fillRect(int32_t,int32_t,int32_t,int32_t,uint32_t) override;
 void drawChar(int32_t,int32_t,uint16_t,uint32_t,uint32_t,uint8_t) override;
 int16_t drawChar(uint16_t,int32_t,int32_t,uint8_t) override;
 int16_t drawChar(uint16_t,int32_t,int32_t) override;
 using TFT_eSPI::pushImage;
 void pushImage(int32_t,int32_t,int32_t,int32_t,uint16_t*) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,const uint16_t*) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,uint16_t*,uint16_t) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,const uint16_t*,uint16_t) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,uint8_t*,bool=true,uint16_t* =nullptr) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,const uint8_t*,bool,uint16_t* =nullptr) override;
 void pushImage(int32_t,int32_t,int32_t,int32_t,uint8_t*,uint8_t,bool=true,uint16_t* =nullptr) override;
};
#else
using SystemTFT=TFT_eSPI;
#endif
