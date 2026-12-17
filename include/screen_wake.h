#pragma once
#include <stdint.h>
                                                                              
                                                                              
class ScreenWakeGesture {
 uint8_t count=0;uint32_t first=0;
public:
 void reset(){count=0;}
 bool press(uint8_t sw,uint32_t now){
  if(sw!=15){reset();return false;}
  if(!count||uint32_t(now-first)>1200){count=1;first=now;return false;}
  if(++count<3)return false;
  reset();return true;
 }
};
