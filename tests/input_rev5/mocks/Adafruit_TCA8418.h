#pragma once
#include <deque>
#include <vector>
#include <cstdint>
#include <cassert>
#include "Wire.h"
extern std::deque<int> keyEvents;extern uint8_t keyRegs[48];extern bool failConfig;
extern uint32_t clockMs;
                                                                              
                                                                           
                                                                                   
namespace TcaModel {
struct Write{uint8_t reg,value;};
struct State{bool stuckFIFO=false,failPark=false,failMatrix=false;std::vector<Write> writes;};
inline State& state(){static State s;return s;}
inline void partialMux(){keyRegs[1]=1;keyRegs[0x1d]=15;keyRegs[0x1e]=32;keyRegs[0x1f]=0;keyRegs[0x24]=63;}
inline bool noNativeParkOrOutput(){for(const auto& w:state().writes){if((w.reg==0x1d||w.reg==0x1e)&&w.value==0)return false;if(w.reg==0x24&&w.value!=0)return false;if(w.reg>=0x29&&w.reg<=0x2b&&w.value!=0)return false;}return true;}
}
struct Adafruit_TCA8418 {
 bool begin(uint8_t a,TwoWire*){if(a!=0x34)return false;for(uint8_t r=0x23;r<=0x25;++r)writeRegister(r,0);for(uint8_t r=0x20;r<=0x22;++r)writeRegister(r,255);for(uint8_t r=0x1a;r<=0x1c;++r)writeRegister(r,255);return true;}
 bool matrix(uint8_t r,uint8_t c){writeRegister(0x1D,(1u<<r)-1);writeRegister(0x1E,(1u<<c)-1);return r==4&&c==6;}
 void flush(){keyEvents.clear();}
 int available(){return TcaModel::state().stuckFIFO?15:keyEvents.size();}
 int getEvent(){if(TcaModel::state().stuckFIFO)return 0;if(keyEvents.empty())return 0;int a=keyEvents.front();keyEvents.pop_front();return a;}
 void writeRegister(uint8_t r,uint8_t v){assert(r<48);TcaModel::state().writes.push_back({r,v});if(TcaModel::state().failPark&&r>=0x1d&&r<=0x1f&&v==0)return;if(TcaModel::state().failMatrix&&r>=0x1d&&r<=0x1e&&v)return;if(r==1&&failConfig)keyRegs[r]=0;else keyRegs[r]=v&((r==0x19||r==0x1c||r==0x1f||r==0x22||r==0x25||r==0x28||r==0x2b||r==0x2e)?3:255);}
 uint8_t readRegister(uint8_t r){return keyRegs[r];}
 void enableDebounce(){for(uint8_t r=0x29;r<=0x2b;++r)writeRegister(r,0);}
};
