#pragma once
#include "wheel_raster.h"
namespace WheelMenu {
constexpr unsigned FRAME_MS=30;
void begin();void leave();void drawPrepared(const WheelRaster::Model& model,int x,int y,int w,int h);
inline void copy(char* d,const char* s,size_t n){if(!s)s="";size_t i=0;for(;i+1<n&&s[i];++i)d[i]=s[i];d[i]=0;}
template<class Label>void draw(const ClassicList::State& state,int count,Label label,uint16_t color,uint8_t size=1,
 int x=0,int y=24,int w=320,int h=216,const char* heading="",const char* detail="",const char* notice=""){
 WheelRaster::Model m;m.state=state;m.count=count;m.color=color;m.size=size;copy(m.heading,heading,sizeof(m.heading));copy(m.detail,detail,sizeof(m.detail));copy(m.notice,notice,sizeof(m.notice));
 int first=count==1?0:-4,last=count==1?0:4;
 for(int off=first;count>0&&off<=last;++off){int k=m.slots++,index=(state.cursor+off+count*8)%count;m.indices[k]=index;m.offsets[k]=off;copy(m.labels[k],label(index),sizeof(m.labels[k]));}
 drawPrepared(m,x,y,w,h);
}
}
