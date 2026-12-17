#pragma once
#include <cstdint>
extern uint8_t keyRegs[48];
namespace MockGPIO{inline bool& enabled(){static bool v=false;return v;}inline uint32_t& pressed(){static uint32_t v=0;return v;}inline bool& fail(){static bool v=false;return v;}}
struct TwoWire {
 uint8_t reg=0,pos=0,address=0;
 void begin(int,int,int);void setTimeOut(int){}
 void beginTransmission(uint8_t a){address=a;pos=0;}
 void write(uint8_t v){if(!pos)reg=v;else if(reg<48)keyRegs[reg]=v&((reg==0x19||reg==0x1c||reg==0x1f||reg==0x22||reg==0x25||reg==0x28||reg==0x2b||reg==0x2e)?3:255);++pos;}
 int endTransmission(bool=true){return MockGPIO::enabled()&&!MockGPIO::fail()&&address==0x34?0:2;}
 uint8_t requestFrom(uint8_t,uint8_t n){return MockGPIO::enabled()&&!MockGPIO::fail()?n:0;}
 int read(){if(reg==0x14){unsigned rows=15;for(unsigned sw=0;sw<24;++sw)if((MockGPIO::pressed()&(1u<<sw))&&(keyRegs[0x24]&(1u<<(sw/4))))rows&=~(1u<<(sw%4));return rows;}return reg<48?keyRegs[reg]:0;}
};extern TwoWire Wire;
