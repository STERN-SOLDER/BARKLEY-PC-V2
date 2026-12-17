#pragma once
#include "input_rev5.h"
namespace KeyboardTestModel {
constexpr uint32_t POPULATED=0xffffffu&~(1u<<11);
struct Key {uint8_t sw,x,y,w,h;const char* label;};
                                                                              
                                                                          
static const Key keys[]={
 {0,6,61,38,27,"Q"},{4,47,61,38,27,"W"},{8,88,61,38,27,"E"},{12,129,61,38,27,"R"},{16,170,61,38,27,"T"},{20,211,61,38,27,"BACK"},
 {1,6,92,38,27,"A"},{5,47,92,38,27,"S"},{9,88,92,38,27,"D"},{13,129,92,38,27,"F"},{17,170,92,38,27,"G"},{22,211,92,38,27,"H"},
 {2,6,123,38,27,"Z"},{6,47,123,38,27,"X"},{10,88,123,38,27,"C"},{14,129,123,38,27,"V"},{18,170,123,38,27,"B"},{23,211,123,38,27,"N"},
 {3,6,154,48,27,"CTRL"},{7,58,154,38,27,"FN"},{15,99,154,96,27,"SPACE"},{19,199,154,50,27,"SHIFT"},
 {21,255,92,59,89,"ENTER"}
};
struct State {
 uint32_t held=0,seen=0,released=0;uint8_t lastSW=255;bool down=false;int32_t encoder=0;
 void reset(uint32_t initial=0){held=initial&POPULATED;seen=released=0;lastSW=255;down=false;encoder=0;}
 bool raw(uint8_t raw){
  const unsigned id=raw&127;if(!id||id>80)return false;
  const unsigned row=(id-1)/10,col=(id-1)%10,sw=col*4+row;
  if(row>=4||col>=6||sw==11)return false;
  const uint32_t bit=1u<<sw;const bool pressed=(raw&128)!=0;
  if(bool(held&bit)==pressed)return false;
  lastSW=sw;down=pressed;
  if(pressed){held|=bit;seen|=bit;}
  else{held&=~bit;if(seen&bit)released|=bit;}
  return true;
 }
 unsigned checked() const{return __builtin_popcount(released&POPULATED);}
 bool back(const BPCInput::Event& e)const{return e.pressed()&&e.source==BPCInput::Source::Matrix&&e.sw==21&&(held&(1u<<3));}
};
}
