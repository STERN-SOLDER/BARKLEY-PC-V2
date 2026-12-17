#pragma once
#include <stdint.h>
                                                                              
                                                                            
namespace Haptic {
struct Envelope {
 bool active=false,used=false;uint8_t level=2;uint64_t start=0,last=0;
 static constexpr uint32_t DURATION_US=85000,COOLDOWN_US=150000;
 static uint32_t duration(uint8_t level){static const uint32_t us[]={30000,40000,55000,70000,85000};return us[level>=1&&level<=5?level-1:1];}
 bool request(uint64_t now,uint8_t strength){
  if(active||(used&&now-last<COOLDOWN_US)||strength<1||strength>5)return false;
  active=used=true;level=strength;start=last=now;return true;
 }
 bool drive(uint64_t now){
  if(!active)return false;uint64_t age=now-start;
  if(age>=duration(level)){active=false;return false;}
  return true;                                                               
 }
 void cancel(){active=false;}
};
}
