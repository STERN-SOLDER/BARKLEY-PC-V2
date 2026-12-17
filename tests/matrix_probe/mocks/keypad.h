#pragma once
#include "Wire.h"
extern unsigned restores,handoffs;
struct KeypadMock {
 bool ready=true;uint8_t address(){return 0x34;}
 void prepareHandoff(){++handoffs;ready=false;regs[0x1d]=regs[0x1e]=regs[0x1f]=regs[0x23]=regs[0x24]=regs[0x25]=0;}
 bool begin(){++restores;if(ioFail)return ready=false;regs[1]=1;regs[0x1d]=15;regs[0x1e]=63;regs[0x1f]=regs[0x23]=regs[0x25]=0;regs[0x24]=63;return ready=true;}
};extern KeypadMock Keypad;
