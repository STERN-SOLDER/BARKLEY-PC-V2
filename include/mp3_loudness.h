#pragma once
#include <stdint.h>
namespace MP3Loudness {
                                                                            
                                                                           
struct Limiter {
 uint32_t gain=131072;
 void reset(){gain=131072;}
 int16_t process(int16_t left,int16_t right,uint8_t volume,bool boosted){
  const int32_t mono=(int32_t(left)+right)/2;
  if(!boosted)return int16_t(mono*(volume>100?100:volume)/100);
  gain+=(131072-gain+4095)/4096;
  uint32_t magnitude=mono<0?uint32_t(-mono):uint32_t(mono);
  if(uint64_t(magnitude)*gain>uint64_t(32760)*65536)gain=uint64_t(32760)*65536/magnitude;
  const int32_t sample=int64_t(mono)*gain/65536;
  return int16_t(sample*(volume>100?100:volume)/100);
 }
};
}
