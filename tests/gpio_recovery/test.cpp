#include "keypad_gpio.h"
#include <cassert>
#include <cstdio>
#include <cstring>
struct IO {
 uint8_t regs[48]={};uint32_t pressed=0;unsigned reads=0,writes=0,settles=0;int failReg=-1,corruptReg=0x29;bool corrupt=false;uint8_t corruptMask=1;
 bool write(uint8_t r,uint8_t v){++writes;assert(r<48);if(r>=0x17&&r<=0x19)assert(v==0);                             
  if(r==failReg)return false;regs[r]=v&((r==0x19||r==0x1c||r==0x1f||r==0x22||r==0x25||r==0x28||r==0x2b||r==0x2e)?3:255);assert(regs[0x23]==0&&regs[0x25]==0);return true;}
 bool read(uint8_t r,uint8_t& v){++reads;if(r==failReg)return false;v=regs[r];if(r==0x14){v=15;for(unsigned sw=0;sw<24;++sw)if((pressed&(1u<<sw))&&(regs[0x24]&(1u<<(sw/4))))v&=~(1u<<(sw%4));}if(corrupt&&r==corruptReg)v^=corruptMask;return true;}
 void settle(){++settles;assert(__builtin_popcount(regs[0x24])==1);}
};
int main(){
 GPIOInput::Scanner s;IO io;uint32_t now=0xfffffff0;assert(s.begin(io,now));assert(io.regs[0x2b]==3);
 auto initial=io.settles;for(int n=0;n<1000;++n){now+=12;assert(s.poll(io,now));}assert(io.settles==initial&&s.available()==0);                                     
 for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;
  io.pressed=1u<<sw;now+=32;assert(s.poll(io,now));assert(!s.available());now+=32;assert(s.poll(io,now));assert(s.available()==1);auto raw=s.next();assert(raw==int((sw%4)*10+sw/4+129));
  for(int n=0;n<5;++n){now+=32;assert(s.poll(io,now)&&!s.available());}
  io.pressed=0;now+=32;assert(s.poll(io,now)&&!s.available());now+=32;assert(s.poll(io,now)&&s.available()==1);assert(s.next()==int((sw%4)*10+sw/4+1));assert(!s.next());
 }
                                                              
 io.pressed=1u<<7;now+=32;s.poll(io,now);io.pressed=0;now+=32;s.poll(io,now);now+=32;s.poll(io,now);assert(!s.available());
                                                                 
 io.pressed=(1u<<0)|(1u<<1)|(1u<<4)|(1u<<5);for(int n=0;n<3;++n){now+=32;s.poll(io,now);}assert(s.available()==4);while(s.available())assert(s.next()&128);io.pressed=0;for(int n=0;n<3;++n){now+=32;s.poll(io,now);}assert(s.available()==4);while(s.available())assert(!(s.next()&128));
                                                                    
 io.pressed=GPIOInput::KEYS;for(int n=0;n<3;++n){now+=32;s.poll(io,now);}assert(s.available()==23);while(s.available())assert(s.next()&128);io.pressed=0;for(int n=0;n<3;++n){now+=32;s.poll(io,now);}assert(s.available()==23);while(s.available())assert(!(s.next()&128));
                                    
 io.pressed=1u<<11;for(int n=0;n<3;++n){now+=32;s.poll(io,now);}assert(!s.available());io.pressed=0;
 io.failReg=0x14;now+=32;assert(!s.poll(io,now)&&!s.available());io.failReg=-1;assert(s.begin(io,now));
 io.corrupt=true;assert(!s.begin(io,now)&&s.errorKind()==3&&s.errorRegister()==0x29);
 io.corruptReg=0x2b;io.corruptMask=1;assert(!s.begin(io,now)&&s.errorRegister()==0x2b&&s.errorExpected()==3&&s.errorActual()==2);
                                                                 
 io.corruptMask=0xfc;assert(s.begin(io,now));io.corrupt=false;assert(s.begin(io,now));
 io.pressed=1u<<21;assert(!GPIOInput::armWake(io));io.pressed=0;assert(GPIOInput::armWake(io)&&io.regs[1]==2&&io.regs[0x1a]==2&&io.regs[0x24]==32);
 puts("PASS actual GPIO Scanner:all23 raw edges, no high drivers, idle without full sweep, debounce/held keys, diode-board multi-key rectangles, reserved bits masked with real-bit fault detection, absentSW11, millis rollover, I2C/readback errors and held-Enter wake refusal");
}
