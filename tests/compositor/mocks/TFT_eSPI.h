#pragma once
#include "Arduino.h"
#define PSRAM_ENABLE 3
#define TFT_BLACK 0
inline std::vector<uint8_t> panelCommands;
inline std::vector<uint16_t> physical(320*240);inline unsigned physicalWrites=0;
class TFT_eSPI {
protected:
 int32_t _xDatum=0,_yDatum=0,_xWidth=320,_yHeight=240,_vpX=0,_vpY=0,_vpW=320,_vpH=240;bool _vpDatum=false,_vpOoB=false,swap=false;
 bool point(int& x,int& y){x+=_xDatum;y+=_yDatum;return !_vpOoB&&x>=_vpX&&x<_vpW&&y>=_vpY&&y<_vpH;}
 void direct(int x,int y,uint16_t c){if(point(x,y)){physical[y*320+x]=c;++physicalWrites;}}
public:
 void writecommand(uint8_t command){panelCommands.push_back(command);}
 uint32_t textcolor=0xffff,textbgcolor=0,bitmap_fg=0xffff,bitmap_bg=0;uint8_t textfont=1,textsize=1;
 virtual ~TFT_eSPI(){}bool getSwapBytes(){return swap;}void setSwapBytes(bool b){swap=b;}
 void setViewport(int x,int y,int w,int h,bool d=true){_vpX=x;_vpY=y;_vpW=x+w;_vpH=y+h;_xDatum=d?x:0;_yDatum=d?y:0;_xWidth=d?w:320;_yHeight=d?h:240;_vpDatum=d;_vpOoB=w<1||h<1;}
 void resetViewport(){setViewport(0,0,320,240,false);}void setOrigin(int x,int y){_xDatum=x;_yDatum=y;}
 void setTextFont(uint8_t f){textfont=f;}void setTextSize(uint8_t s){textsize=s;}void setTextColor(uint32_t f,uint32_t b){textcolor=f;textbgcolor=b;}void setTextWrap(bool,bool){}
 virtual void drawPixel(int32_t x,int32_t y,uint32_t c){direct(x,y,c);}
 virtual void fillRect(int32_t x,int32_t y,int32_t w,int32_t h,uint32_t c){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)drawPixel(x+xx,y+yy,c);}
 virtual void drawFastHLine(int32_t x,int32_t y,int32_t w,uint32_t c){fillRect(x,y,w,1,c);}virtual void drawFastVLine(int32_t x,int32_t y,int32_t h,uint32_t c){fillRect(x,y,1,h,c);}
 void fillScreen(uint32_t c){fillRect(0,0,320,240,c);}
 virtual void drawChar(int32_t x,int32_t y,uint16_t,uint32_t f,uint32_t,uint8_t){drawPixel(x,y,f);}
 virtual int16_t drawChar(uint16_t c,int32_t x,int32_t y,uint8_t){drawChar(x,y,c,textcolor,textbgcolor,textsize);return 6;}
 virtual int16_t drawChar(uint16_t c,int32_t x,int32_t y){return drawChar(c,x,y,textfont);}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* p){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint16_t c=p[yy*w+xx];if(!swap)c=(c>>8)|(c<<8);direct(x+xx,y+yy,c);}}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint16_t* p){TFT_eSPI::pushImage(x,y,w,h,const_cast<uint16_t*>(p));}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* p,uint16_t key){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint16_t c=p[yy*w+xx];if(!swap)c=(c>>8)|(c<<8);if(c!=key)direct(x+xx,y+yy,c);}}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint16_t* p,uint16_t key){TFT_eSPI::pushImage(x,y,w,h,const_cast<uint16_t*>(p),key);}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint8_t* p,bool b=true,uint16_t* m=nullptr){pushImage(x,y,w,h,p,uint8_t(255),b,m);}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,const uint8_t* p,bool b,uint16_t* m=nullptr){TFT_eSPI::pushImage(x,y,w,h,const_cast<uint8_t*>(p),b,m);}
 virtual void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint8_t* p,uint8_t key,bool b=true,uint16_t* m=nullptr){int stride=b?w:(w+1)/2;for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint8_t i=b?p[yy*stride+xx]:(p[yy*stride+xx/2]>>(xx%2?0:4))&15;if(i!=key)direct(x+xx,y+yy,m?m[i]:i);}}
};
class TFT_eSprite:public TFT_eSPI {
 std::vector<uint16_t> pixels;
public:
 TFT_eSprite(TFT_eSPI*){}void setAttribute(int,bool){}void setColorDepth(int){}void* createSprite(int w,int h){pixels.resize(w*h);return pixels.data();}void* getPointer(){return pixels.data();}
 void fillSprite(uint32_t c){uint16_t wire=(uint16_t(c)>>8)|(uint16_t(c)<<8);std::fill(pixels.begin(),pixels.end(),wire);}
 void drawPixel(int32_t x,int32_t y,uint32_t c)override{if(point(x,y))pixels[y*320+x]=(uint16_t(c)>>8)|(uint16_t(c)<<8);}
 void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* p,uint8_t=0){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){uint16_t c=p[yy*w+xx];if(!swap)c=(c>>8)|(c<<8);drawPixel(x+xx,y+yy,c);}}
};
