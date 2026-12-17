#pragma once
#include <stdint.h>
#include <initializer_list>
                                                                    
                                                                            
namespace GPIOInput {
constexpr uint32_t KEYS=0xffffffu&~(1u<<11);
class Scanner {
 uint32_t stable=0,candidate=0,blocked=0,changedAt=0,lastPoll=0;bool started=false;
 uint8_t queue[48]={},head=0,count=0;
 uint8_t failure=0,failedReg=0,failedExpected=0,failedActual=0;
 static uint8_t mask(uint8_t r){return r==0x19||r==0x1c||r==0x1f||r==0x22||r==0x25||r==0x28||r==0x2b||r==0x2e?3:255;}
 template<class IO> bool put(IO& io,uint8_t r,uint8_t v){if(io.write(r,v))return true;failure=1;failedReg=r;return false;}
 template<class IO> bool get(IO& io,uint8_t r,uint8_t& v){if(io.read(r,v))return true;failure=2;failedReg=r;return false;}
 template<class IO> bool check(IO& io,uint8_t r,uint8_t expected){uint8_t actual=0;if(!get(io,r,actual))return false;if((actual&mask(r))==(expected&mask(r)))return true;failure=3;failedReg=r;failedExpected=expected&mask(r);failedActual=actual;return false;}
 template<class IO> bool sampleMatrix(IO& io,uint32_t& sample){
  sample=0;
  for(unsigned col=0;col<6;++col){
   if(!put(io,0x24,uint8_t(1u<<col)))return false;
   io.settle();uint8_t rows=0,discarded=0;
   if(!get(io,0x14,discarded)||!get(io,0x14,rows)){put(io,0x24,63);return false;}
   for(unsigned row=0;row<4;++row)if(!(rows&(1u<<row)))sample|=1u<<(col*4+row);
  }
  sample&=KEYS;return put(io,0x24,63);
 }
 void push(unsigned sw,bool down){queue[(head+count)%48]=uint8_t((sw%4)*10+sw/4+1+(down?128:0));++count;}
public:
 template<class IO> bool begin(IO& io,uint32_t now){
  started=false;failure=failedReg=failedExpected=failedActual=0;head=count=0;stable=candidate=blocked=0;changedAt=lastPoll=now-32;
                                                                             
  for(uint8_t r:{uint8_t(1),uint8_t(3),uint8_t(0x23),uint8_t(0x24),uint8_t(0x25),uint8_t(0x1d),uint8_t(0x1e),uint8_t(0x1f)})if(!put(io,r,0))return false;
  for(uint8_t r=0x17;r<=0x22;++r)if(!put(io,r,0))return false;
  for(uint8_t r=0x29;r<=0x2b;++r)if(!put(io,r,r==0x2b?3:255))return false;
  for(uint8_t r=0x2c;r<=0x2e;++r)if(!put(io,r,0))return false;
  if(!put(io,0x24,63))return false;                                              
  uint8_t v=0;
  for(uint8_t r:{uint8_t(1),uint8_t(0x1d),uint8_t(0x1e),uint8_t(0x1f),uint8_t(0x23),uint8_t(0x25),uint8_t(0x2c),uint8_t(0x2d),uint8_t(0x2e)})if(!check(io,r,0))return false;
  if(!check(io,0x24,63))return false;
  for(uint8_t r=0x29;r<=0x2b;++r)if(!check(io,r,r==0x2b?3:255))return false;
                                                                            
  if(!get(io,0x14,v)||!get(io,0x14,v))return false;
  if((v&15)!=15&&!sampleMatrix(io,blocked))return false;
  return started=true;
 }
 template<class IO> bool poll(IO& io,uint32_t now){
  if(!started)return false;
  if(count||uint32_t(now-lastPoll)<(stable||candidate?30u:12u))return true;
  lastPoll=now;uint8_t rows=0;
  if(!io.read(0x14,rows))return started=false;
  if((rows&15)==15&&!stable&&!candidate){blocked=0;return true;}                                  
  uint32_t sample=0;if(!sampleMatrix(io,sample))return started=false;
  blocked&=sample;sample&=~blocked;
                                                                      
                                                                                
  if(sample!=candidate){candidate=sample;changedAt=now;return true;}
  if(uint32_t(now-changedAt)<12)return true;
  uint32_t diff=stable^sample;
                                                                                  
  for(unsigned sw:{3u,7u,19u})if((diff&(1u<<sw))&&!(sample&(1u<<sw)))push(sw,false);
  for(unsigned sw=0;sw<24;++sw)if(sw!=3&&sw!=7&&sw!=19&&(diff&(1u<<sw))&&!(sample&(1u<<sw)))push(sw,false);
  for(unsigned sw:{3u,19u,7u})if((diff&(1u<<sw))&&(sample&(1u<<sw)))push(sw,true);
  for(unsigned sw=0;sw<24;++sw)if(sw!=3&&sw!=7&&sw!=19&&(diff&(1u<<sw))&&(sample&(1u<<sw)))push(sw,true);
  stable=sample;return true;
 }
 uint8_t errorKind()const{return failure;}
 uint8_t errorRegister()const{return failedReg;}
 uint8_t errorExpected()const{return failedExpected;}
 uint8_t errorActual()const{return failedActual;}
 int available()const{return count;}
 int next(){if(!count)return 0;uint8_t v=queue[head];head=(head+1)%48;--count;return v;}
 void flush(){head=count=0;}
 void stop(){started=false;flush();}
};
                                                                                 
                                                                   
template<class IO> bool armWake(IO& io){
 for(uint8_t r:{uint8_t(1),uint8_t(0x1a),uint8_t(0x1b),uint8_t(0x1c),uint8_t(0x20),uint8_t(0x21),uint8_t(0x22),uint8_t(0x26),uint8_t(0x27),uint8_t(0x28)})if(!io.write(r,0))return false;
 if(!io.write(0x24,32))return false;
 io.settle();uint8_t v=0;
 if(!io.read(0x14,v)||!io.read(0x14,v)||(v&2)==0)return false;
 for(uint8_t r=0x11;r<=0x13;++r)if(!io.read(r,v))return false;
 if(!io.write(2,31)||!io.write(0x1a,2)||!io.write(1,2))return false;
 return io.read(0x24,v)&&v==32&&io.read(0x1a,v)&&v==2&&io.read(1,v)&&v==2;
}
}
