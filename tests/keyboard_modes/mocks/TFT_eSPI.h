#pragma once
#include "Arduino.h"
#include "glcdfont.c"
struct TFT_eSPI {
 int width=320,height=240,vx=0,vy=0,cx=0,cy=0;uint16_t fg=65535,bg=0;unsigned images=0;bool indexed=false;
 std::vector<uint16_t> pixels=std::vector<uint16_t>(320*240);
 void pixel(int x,int y,uint16_t c){x+=vx;y+=vy;if(x>=0&&y>=0&&x<width&&y<height)pixels[y*width+x]=c;}
 void fillRect(int x,int y,int w,int h,int c){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)pixel(x+xx,y+yy,c);}
 static bool rounded(int x,int y,int w,int h,int r){if(x<0||y<0||x>=w||y>=h)return false;int dx=x<r?r-1-x:x>=w-r?x-(w-r):0;int dy=y<r?r-1-y:y>=h-r?y-(h-r):0;return dx*dx+dy*dy<=r*r;}
 void fillRoundRect(int x,int y,int w,int h,int r,int c){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)if(rounded(xx,yy,w,h,r))pixel(x+xx,y+yy,c);}
 void drawRoundRect(int x,int y,int w,int h,int r,int c){for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)if(rounded(xx,yy,w,h,r)&&!rounded(xx-1,yy-1,w-2,h-2,r-1))pixel(x+xx,y+yy,c);}
 void setTextFont(int n){assert(n==1);}void setTextSize(int n){assert(n==1);}void setTextWrap(bool,bool){}void setTextColor(uint16_t f,uint16_t b){fg=f;bg=b;}void setCursor(int x,int y){cx=x;cy=y;}
 void print(const char* s){for(;*s;++s){unsigned c=(unsigned char)*s;for(int x=0;x<6;++x)for(int y=0;y<8;++y)pixel(cx+x,cy+y,x<5&&(font[c*5+x]&(1<<y))?fg:bg);cx+=6;}}
 void print(unsigned n){print(std::to_string(n).c_str());}void print(int n){print(std::to_string(n).c_str());}
 void setViewport(int x,int y,int,int){vx=x;vy=y;}void resetViewport(){vx=vy=0;}
};
inline bool failSprite=false;
struct TFT_eSprite:TFT_eSPI {
 TFT_eSPI* target;uint16_t palette[16]={};bool allocated=false;
 TFT_eSprite(TFT_eSPI* t):target(t){indexed=true;}
 void setColorDepth(int n){assert(n==4);}void* createSprite(int w,int h){if(failSprite)return nullptr;width=w;height=h;pixels.assign(w*h,0);allocated=true;return pixels.data();}
 void setPaletteColor(int i,uint16_t c){palette[i]=c;}
 void deleteSprite(){allocated=false;pixels.clear();}
 void pushSprite(int x,int y,int sx,int sy,int w,int h){assert(allocated);++target->images;for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)target->pixel(x+xx,y+yy,palette[pixels[(sy+yy)*width+sx+xx]]);}
};
