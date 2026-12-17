#pragma once
#include <stdint.h>
#include <cassert>
extern uint8_t regs[48],driveFaults;extern uint32_t pressed;extern bool ioFail;
struct TwoWire {
 uint8_t reg=0,value=0,n=0;
 void beginTransmission(uint8_t a){assert(a==0x34);n=0;}
 void write(uint8_t v){if(n++==0)reg=v;else value=v;}
 uint8_t endTransmission(bool=true){if(ioFail)return 2;if(n==2){assert(reg<48);if(reg==0x23||reg==0x25)assert(value==0);if(reg==0x24&&value){assert(value<=32&&!(value&(value-1)));assert(regs[0x18]==0&&regs[0x1d]==0&&regs[0x1e]==0&&regs[0x1f]==0);}regs[reg]=value;}return 0;}
 uint8_t requestFrom(uint8_t,uint8_t n){return ioFail?0:n;}
 int read(){if(reg==0x14){if((regs[0x29]&15)!=15)return 15;uint8_t rows=15;for(unsigned c=0;c<6;++c)if((regs[0x24]&(1<<c))&&!(regs[0x18]&(1<<c)))for(unsigned r=0;r<4;++r)if(pressed&(1u<<(c*4+r)))rows&=~(1u<<r);return rows;}
 if(reg==0x15)return (63&~regs[0x24])|(regs[0x24]&driveFaults);return regs[reg];}
};extern TwoWire Wire;
