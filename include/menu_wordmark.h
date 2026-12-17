#pragma once
#include "stern_logo.h"
namespace MenuWordmark {
                                                                         
constexpr int X=6,Y=27,END=314,STRIP_X=X+SternLogo::W,STRIP_Y=Y,STRIP_H=SternLogo::H;
inline uint16_t shade(uint16_t color,unsigned level){return uint16_t((((color>>11)&31)*level/255)<<11)|uint16_t((((color>>5)&63)*level/255)<<5)|uint16_t((color&31)*level/255);}
inline uint16_t stripPixel(int x,int y,uint16_t color){
 if(x<STRIP_X||x>=END||y<STRIP_Y||y>=STRIP_Y+STRIP_H)return 0;
 const unsigned width=END-STRIP_X,dx=x-STRIP_X,dy=y-STRIP_Y,solid=width/3;
 if(dx<solid)return color;
 const unsigned tail=width-solid,p=dx-solid;if(p+3>=tail)return 0;
 const unsigned remaining=tail-p,coverage=remaining*255/tail;
 const unsigned random=((dx/2)*73u+(dy/2)*151u+47u)%256;
 if(random>coverage)return 0;
 return shade(color,coverage*coverage/255);
}
template<class G>void draw(G& g,uint16_t color){
 for(int y=0;y<SternLogo::H;++y)for(int x=0;x<SternLogo::W;++x)if(SternLogo::pixel(x,y))g.drawPixel(X+x,Y+y,color);
 for(int y=STRIP_Y;y<STRIP_Y+STRIP_H;++y)for(int x=STRIP_X;x<END;++x){auto c=stripPixel(x,y,color);if(c)g.drawPixel(x,y,c);}
}
}
