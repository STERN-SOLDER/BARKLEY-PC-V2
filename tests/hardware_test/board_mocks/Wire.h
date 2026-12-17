#pragma once
#include <cstdint>
#include <vector>
struct TwoWire {
 uint8_t address=0,pointer=0,pos=0;uint8_t ip[256]={0x35},gauge[256]={};bool ipOn=true,gaugeOn=false;std::vector<uint8_t> writes;
 uint8_t toggleSYS0OnReadback=0;unsigned sys0Reads=0,requests=0;bool stopRequired=true,lastStop=true,shortIP=false;
 void begin(int,int,int);void setTimeOut(int){}void beginTransmission(uint8_t a){address=a;pos=0;}
 void write(uint8_t v){if(!pos)pointer=v;else if(address==0x75){ip[pointer]=v;writes.push_back(pointer);}++pos;}
 int endTransmission(bool stop=true){lastStop=stop;return (address==0x75&&ipOn)||(address==0x36&&gaugeOn)?0:2;}
 uint8_t requestFrom(uint8_t a,uint8_t n){++requests;if(a==0x75&&(shortIP||(stopRequired&&!lastStop)))return 0;return (a==0x75&&ipOn)||(a==0x36&&gaugeOn)?n:0;}int read(){if(address==0x75&&pointer==0&&toggleSYS0OnReadback&&++sys0Reads==2)ip[0]^=toggleSYS0OnReadback;return address==0x36?gauge[pointer++]:ip[pointer++];}
};extern TwoWire Wire;
