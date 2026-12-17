#pragma once
#include <stdint.h>
#include "status_led.h"
namespace MP3MusicLED {
constexpr uint8_t LIMIT=38;                                                          
inline StatusLED::Color color(uint8_t hue,uint8_t value){
 unsigned segment=hue/43,remainder=(hue%43)*6;
 uint8_t rising=uint16_t(value)*remainder/255,falling=uint16_t(value)*(255-remainder)/255;
 switch(segment){case 0:return {value,rising,0};case 1:return {falling,value,0};case 2:return {0,value,rising};case 3:return {0,falling,value};case 4:return {rising,0,value};default:return {value,0,falling};}
}
struct Envelope {
 uint16_t level=0;
 StatusLED::Frame sample(uint16_t peak,bool playing,uint32_t now){
  if(!playing){level=0;return {};}
  level=peak>=level?peak:level>1800?level-1800:0;
  const uint8_t value=level<64?0:level>=16384?LIMIT:uint32_t(level)*LIMIT/16384;
  const uint8_t hue=uint8_t(now/16);
  return {color(hue,value),color(uint8_t(hue+96),value)};
 }
};
}
