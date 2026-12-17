#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "wheel_assets.h"
#include "classic_list.h"
namespace WheelRaster {
constexpr int MAX_SLOTS=9;
struct Model {
 ClassicList::State state;int count=0,slots=0;uint16_t color=0xfe60;uint8_t size=1;
 int indices[MAX_SLOTS]={},offsets[MAX_SLOTS]={};char labels[MAX_SLOTS][128]={};
 char detail[80]={},heading[64]={},notice[104]={};
};
struct Surface {
 uint16_t* pixels;int w,h,y0,rows;
 Surface(uint16_t* p,int width,int height,int top,int count):pixels(p),w(width),h(height),y0(top),rows(count){}
 void put(int x,int y,uint16_t c){if(x>=0&&x<w&&y>=y0&&y<y0+rows)pixels[(y-y0)*w+x]=c;}
 uint16_t get(int x,int y)const{return x>=0&&x<w&&y>=y0&&y<y0+rows?pixels[(y-y0)*w+x]:0;}
};
inline int clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
inline uint16_t tint(uint16_t c,int a){a=clamp(a,0,255);return uint16_t(((((c>>11)&31)*a/255)<<11)|((((c>>5)&63)*a/255)<<5)|((c&31)*a/255));}
inline uint16_t mix(uint16_t a,uint16_t b,int alpha){alpha=clamp(alpha,0,255);int r=(((a>>11)&31)*(255-alpha)+((b>>11)&31)*alpha)/255;int g=(((a>>5)&63)*(255-alpha)+((b>>5)&63)*alpha)/255;int blue=((a&31)*(255-alpha)+(b&31)*alpha)/255;return uint16_t((r<<11)|(g<<5)|blue);}

inline unsigned code(const char*& p){unsigned c=(uint8_t)*p++;if(c>=0xc0&&c<0xe0&&*p){c=((c&31)<<6)|((uint8_t)*p++&63);}else if(c>=0xe0&&c<0xf0&&p[0]&&p[1]){c=((c&15)<<12)|(((uint8_t)*p&63)<<6)|((uint8_t)p[1]&63);p+=2;}if(c>='a'&&c<='z')c-=32;if(c>=0x430&&c<=0x44f)c-=32;if(c==0x451)c=0x401;return c;}
inline const WheelAssets::Glyph& glyph(unsigned c){if(c>=32&&c<127)return WheelAssets::glyphs[c-32];if(c>=0x410&&c<0x450)return WheelAssets::glyphs[95+c-0x410];if(c==0x401)return WheelAssets::glyphs[159];return WheelAssets::glyphs['?'-32];}
inline int textWidth(const char* p,int h){int total=0;while(*p){const auto& g=glyph(code(p));total+=(g.width*h+WheelAssets::FONT_SCALE_H/2)/WheelAssets::FONT_SCALE_H;}return total;}
inline void text(Surface& s,const char* p,int cx,int top,int height,int maxWidth,uint16_t color,int opacity=255,int skew=0,int bandTop=-999,int bandBottom=-999,int shadeCenter=-999,int shadeRange=1){
 if(!p||!*p||height<1)return;char shortened[132];int width=textWidth(p,height);if(width>maxWidth){int prior=height;height=height*maxWidth/width;if(height<6)height=6;top+=(prior-height)/2;width=textWidth(p,height);
  if(width>maxWidth){strncpy(shortened,p,127);shortened[127]=0;size_t len=strlen(shortened);while(len&&textWidth(shortened,height)+textWidth("...",height)>maxWidth){--len;while(len&&((uint8_t)shortened[len]&0xc0)==0x80)--len;shortened[len]=0;}strcat(shortened,"...");p=shortened;width=textWidth(p,height);}
 }
 int pen=cx-width/2;const int drawH=(height*WheelAssets::FONT_H+WheelAssets::FONT_SCALE_H/2)/WheelAssets::FONT_SCALE_H;top-=(drawH-height)/2;
 while(*p){const auto& g=glyph(code(p));int w=(g.width*height+WheelAssets::FONT_SCALE_H/2)/WheelAssets::FONT_SCALE_H;if(w<1)w=1;
  for(int y=0;y<drawH;++y){const int yy=top+y;if(yy<s.y0||yy>=s.y0+s.rows)continue;int sy=y*WheelAssets::FONT_H/drawH,shift=skew*(drawH-2*y)/(2*drawH);
   for(int x=0;x<w;++x){int xx=pen+x+shift;if(xx<0||xx>=s.w)continue;int sx=x*g.width/w;unsigned at=sy*g.width+sx;uint8_t b=WheelAssets::font[g.offset+at/2];int a=((at&1)?b&15:b>>4)*17*opacity/255;if(shadeCenter!=-999&&!(yy>=bandTop&&yy<bandBottom))a=a*clamp(255-abs(yy-shadeCenter)*255/shadeRange,0,255)/255;if(!a)continue;
    uint16_t ink=yy>=bandTop&&yy<bandBottom?0:color;s.put(xx,yy,mix(s.get(xx,yy),ink,a));}
  }pen+=w;
 }
}
inline void rotatedNumber(Surface& s,const char* p,int cx,int cy,int height,uint16_t color,int opacity){
 int width=textWidth(p,height),pen=0;const int drawH=(height*WheelAssets::FONT_H+WheelAssets::FONT_SCALE_H/2)/WheelAssets::FONT_SCALE_H;
 while(*p){const auto& g=glyph(code(p));int w=(g.width*height+WheelAssets::FONT_SCALE_H/2)/WheelAssets::FONT_SCALE_H;if(w<1)w=1;
  for(int y=0;y<drawH;++y)for(int x=0;x<w;++x){unsigned at=(y*WheelAssets::FONT_H/drawH)*g.width+x*g.width/w;uint8_t b=WheelAssets::font[g.offset+at/2];int a=((at&1)?b&15:b>>4)*17*opacity/255;if(a){int xx=cx+y-drawH/2,yy=cy+width/2-pen-x;s.put(xx,yy,mix(s.get(xx,yy),color,a));}}
  pen+=w;
 }
}
inline int center(int h){return h>=200?96:h/2;}
inline int pitch(int h){return h>=200?40:h>=170?34:28;}
inline void render(Surface s,const Model& m){
 memset(s.pixels,0,size_t(s.w)*s.rows*2);const int cy=center(s.h),barH=s.h>=180?40:34,bt=cy-barH/2,bb=bt+barH;
 for(int y=bt;y<bb;++y)for(int x=0;x<s.w;++x){int d=abs(x-s.w/2),a=clamp(255-d*255/(s.w/2),0,255);a=clamp(a*3/2,0,255);s.put(x,y,tint(m.color,a));}
 if(m.count>0){const int row=pitch(s.h),baseH=m.size==2?38:35;
  for(int k=0;k<m.slots;++k){float rel=float(m.offsets[k])-(m.state.position-m.state.cursor);float distance=fabsf(rel);int h=int(baseH/(1.f+.30f*distance));h=clamp(h,9,baseH);if(m.detail[0]&&distance<.75f)h-=5;
   float dy=rel*row;if(s.h>=200&&distance>1)dy+=(rel<0?1:-1)*(distance-1)*4;int yc=cy+int(dy),fade=clamp(int(255*(1.f-distance*.25f)),0,255);int edge=yc<cy?yc:s.h-yc;fade=fade*clamp(edge*255/30,0,255)/255;
   text(s,m.labels[k],s.w/2+2,yc-h/2-(m.detail[0]&&distance<.75f?4:0),h,s.w-126,m.color,fade,int(-rel*3),bt,bb,cy,row*3);
  }
  if(m.detail[0])text(s,m.detail,s.w/2+2,cy+8,10,s.w-102,0,255,0);
 }
                                                                           
 for(int y=0;y<14;++y)for(int x=0;x<63;++x){int dx=x-55,dy=y-7;if(x<55||dx*dx+dy*dy<=49){uint16_t c=m.color;int a=WheelAssets::logo[y*63+x];s.put(x,cy-7+y,tint(c,255-a));}}
 const float phase=float(m.state.railTarget)+(m.state.position-m.state.cursor);const int railPitch=9,railX=s.w-27;
 for(int n=-16;n<=25;++n){int index=int(floorf(phase))+n,yc=cy+int((index-phase)*railPitch);if(yc<-14||yc>s.h+14)continue;
  int edge=yc<s.h-yc?yc:s.h-yc,fade=clamp(edge*255/35,0,255);fade=fade*fade/255;int blur=edge<13?3:edge<23?2:edge<35?1:0;
  uint16_t c=index>=phase?m.color:uint16_t(0x630c);
  for(int y=0;y<14;++y)for(int x=0;x<29;++x){int a=WheelAssets::rail[blur*29*14+y*29+x]*fade/255;if(a)s.put(railX+x-4,yc+y-7,mix(s.get(railX+x-4,yc+y-7),c,a));}
  if(((index+5)%10+10)%10==0&&edge>20){char number[12];snprintf(number,sizeof(number),"%d",((15-index)%30+30)%30);rotatedNumber(s,number,railX-10,yc,9,c,fade);}

 }
 if(m.heading[0])text(s,m.heading,(s.w-24)/2,3,8,s.w-52,tint(m.color,130));
 if(m.notice[0])text(s,m.notice,(s.w-24)/2,s.h-12,8,s.w-48,m.color);
}
}
