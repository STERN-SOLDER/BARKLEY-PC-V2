#pragma once
#include <stdint.h>
#include <stddef.h>
#include <atomic>
namespace VideoAudio {
                                                                               
class Ring {
 uint8_t* data=nullptr;uint32_t capacity=0;std::atomic<uint32_t> head{0},tail{0};
 std::atomic<uint32_t> delivered{0};std::atomic<bool> starved{false};std::atomic<uint8_t> gain{70};
public:
 void attach(uint8_t* p,uint32_t bytes){data=p;capacity=bytes;reset();}
 void reset(){head.store(0);tail.store(0);delivered.store(0);starved.store(false);}
 uint32_t used()const{return head.load(std::memory_order_acquire)-tail.load(std::memory_order_acquire);}
 uint32_t freeBytes()const{return capacity-used();}
 bool push(const uint8_t* p,uint32_t n){if(!data||(n&1)||n>freeBytes())return false;uint32_t h=head.load(std::memory_order_relaxed);for(uint32_t i=0;i<n;++i)data[(h+i)%capacity]=p[i];head.store(h+n,std::memory_order_release);return true;}
 void volume(uint8_t n){gain.store(n>100?100:n);}
 bool underrun()const{return starved.load();}
 uint32_t clockMs()const{const uint32_t n=delivered.load();return n>2304?uint64_t(n-2304)*1000/44100:0;}
 int32_t read(uint8_t* out,int32_t bytes,bool eof){
  if(!data||bytes<0||(bytes&7))return -1;uint32_t t=tail.load(std::memory_order_relaxed),h=head.load(std::memory_order_acquire);const unsigned volume=gain.load();
  for(int32_t at=0;at<bytes;at+=8){int32_t sample=0;if(h-t>=2){sample=int16_t(uint16_t(data[t%capacity])|uint16_t(data[(t+1)%capacity])<<8);t+=2;}else if(!eof)starved.store(true);
   sample=sample*int(volume)/100;uint16_t value=uint16_t(int16_t(sample));for(int j=0;j<8;j+=2){out[at+j]=uint8_t(value);out[at+j+1]=uint8_t(value>>8);}}
  tail.store(t,std::memory_order_release);delivered.fetch_add(uint32_t(bytes)/4);return bytes;
 }
};
}
