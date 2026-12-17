#pragma once
#include <stdint.h>
#include <string.h>
namespace ChargeAnimation {
constexpr int W=320,H=240,X=0,Y=0;constexpr uint32_t DURATION=2600,FRAME_MS=33;
inline uint32_t rgba(unsigned r,unsigned g,unsigned b,unsigned a){return (r<<24)|(g<<16)|(b<<8)|a;}
inline uint16_t blend(uint16_t bg,uint32_t fg){
 unsigned a=fg&255;if(!a)return bg;const unsigned inv=255-a;
 unsigned r=((((fg>>24)&255)*31/255)*a+((bg>>11)&31)*inv+127)/255;
 unsigned g=((((fg>>16)&255)*63/255)*a+((bg>>5)&63)*inv+127)/255;
 unsigned b=((((fg>>8)&255)*31/255)*a+(bg&31)*inv+127)/255;
 return uint16_t(r<<11)|uint16_t(g<<5)|uint16_t(b);
}
inline bool rounded(int x,int y,int left,int top,int width,int height,int radius){
 if(x<left||y<top||x>=left+width||y>=top+height)return false;
 int dx=x<left+radius?left+radius-x:x>=left+width-radius?x-(left+width-radius-1):0;
 int dy=y<top+radius?top+radius-y:y>=top+height-radius?y-(top+height-radius-1):0;
 return dx*dx+dy*dy<=radius*radius;
}
inline uint32_t batteryPixel(int x,int y,int fill,unsigned fade){
 bool outer=rounded(x,y,24,55,254,130,15),inner=rounded(x,y,29,60,244,120,11);
 bool terminal=rounded(x,y,279,99,18,42,5);
 if((outer&&!inner)||terminal)return rgba(170,255,195,fade*235/255);
 if(inner&&x>=36&&x<36+fill&&y>=67&&y<173)return rgba(40,255,110,fade*145/255);
 return 0;
}
inline void render(uint32_t* layer,uint32_t elapsed){
 unsigned fade=elapsed<200?elapsed*255/200:elapsed>2200?(DURATION-elapsed)*255/(DURATION-2200):255;if(elapsed>=DURATION)fade=0;
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){
  int dx=x<24?24-x:x>278?x-278:0,dy=y<55?55-y:y>185?y-185:0;int distance=dx*dx+dy*dy;
  unsigned a=distance>=5184?0:unsigned(5184-distance)*90/5184;a=a*a/90;a=a*fade/255;
  layer[y*W+x]=rgba(20,235,85,a);
 }
 int fill=elapsed<1150?int(elapsed*232/1150):232;
 if(elapsed<1350){for(int y=55;y<185;++y)for(int x=24;x<297;++x){auto pixel=batteryPixel(x,y,fill,fade);if(pixel&255)layer[y*W+x]=pixel;}return;}
 unsigned phase=elapsed-1350;
 for(int y=55;y<185;y+=4)for(int x=24;x<297;x+=4){
  auto pixel=batteryPixel(x+1,y+1,fill,fade);if(!(pixel&255))continue;
  unsigned seed=((x/4)*73+(y/4)*139+17)%251,delay=seed*2,t=phase>delay?phase-delay:0;
  unsigned alpha=(pixel&255)*(t>=750?0:750-t)/750;pixel=(pixel&0xffffff00)|alpha;
  int px=x+(x-160)*int(t)/420,py=y+(y-120)*int(t)/380-int(t*t/30000);
  for(int yy=0;yy<3;++yy)for(int xx=0;xx<3;++xx)if(px+xx>=0&&px+xx<W&&py+yy>=0&&py+yy<H)layer[(py+yy)*W+px+xx]=pixel;
 }
}
}
