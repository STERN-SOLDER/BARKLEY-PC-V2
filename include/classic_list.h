#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
namespace ClassicList {
struct State {
 int cursor=0; float position=0,velocity=0; int64_t railTarget=0;
 void reset(int index=0){cursor=index;position=float(index);velocity=0;railTarget=index;}
 void step(int direction,int count){
  if(count<1||direction==0)return;railTarget+=direction<0?-1:1;
  if(direction<0){if(cursor==0){cursor=count-1;position=float(count);}else --cursor;velocity-=.55f;}
  else{if(cursor==count-1){cursor=0;position=-1;}else ++cursor;velocity+=.55f;}
                                                                    
  if(cursor-position>2)position=cursor-2;
  if(cursor-position<-2)position=cursor+2;
  if(velocity>1.65f)velocity=1.65f;
  if(velocity<-1.65f)velocity=-1.65f;
 }
 bool animate(){
  velocity=(velocity+(float(cursor)-position)*.30f)*.55f;position+=velocity;
  if(fabsf(position-cursor)<.004f&&fabsf(velocity)<.004f){position=float(cursor);velocity=0;return false;}
  return true;
 }
 bool moving()const{return position!=float(cursor)||velocity!=0;}
};
                                                                                  
                                                                                 
template<class G,class Label> void frame(G& g,const State& state,int count,Label label,
 int originX,int originY,uint16_t active,uint16_t inactive,uint8_t textSize=1){
 if(count<1)return;
 const int neighbourSize=textSize==2?3:2;
 const float offset=state.position-float(state.cursor);
 const int first=count<7?-(count/2):-3,last=count<7?(count-1)/2:3;
 for(int off=first;off<=last;++off){
  const int index=(state.cursor+off+count)%count;
  const float dy=(float(off)-offset)*30;
  const int centre=72+int(dy);
  if(centre<-30||centre>174)continue;
  const char* name=label(index);
  if(off==0){
   const int boxX=originX+27,boxY=originY+centre-18;
   g.fillRect(boxX,boxY,264,36,active);
   const int size=strlen(name)>14?2:3;
   g.setTextSize(size);g.setTextColor(0,active);
   g.setCursor(boxX+(264-int(strlen(name))*6*size)/2,boxY+(36-8*size)/2);g.print(name);
  }else{
   int x=30-int(dy*dy/300);if(x<2)x=2;
   const int size=strlen(name)>15?2:neighbourSize;
   g.setTextSize(size);g.setTextColor(inactive,0);
   g.setCursor(originX+x,originY+centre-4*size);g.print(name);
  }
 }
}
}
