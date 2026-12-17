#pragma once
#include "sdk.h"
#include <vector>
#include <deque>
#include <utility>
struct WireMock {uint8_t keyboard[48]={0,1};std::deque<uint8_t> events;WireMock(){keyboard[0x1d]=15;keyboard[0x1e]=63;}uint8_t address=0,pointer=0,pos=0;uint8_t ip[256]={0x15},gauge[256]={};bool fail=false;int ignoredWrite=-1;std::vector<std::pair<uint8_t,uint8_t>> writes;
 void begin(int,int,int){}void setTimeOut(int){}void beginTransmission(uint8_t a){address=a;pos=0;}void write(uint8_t v){if(!pos)pointer=v;else if(address==0x34){keyboard[pointer]=v;if(pointer==2)levels[15]=HIGH;}else if(address==0x75){if(pointer==0x23||pointer==0x24)assert(!(ip[0]&0x10));writes.emplace_back(pointer,v);if(ignoredWrite!=pointer)ip[pointer]=v;}++pos;}
 int endTransmission(bool=true){return fail||address==0x35?2:0;}uint8_t requestFrom(uint8_t a,uint8_t n){address=a;return fail||address==0x35?0:n;}int read(){if(address==0x34){if(pointer>=0x11&&pointer<=0x13){uint8_t v=keyboard[pointer];keyboard[pointer++]=0;return v;}if(pointer==3)return events.size();if(pointer==4){if(events.empty())return 0;auto e=events.front();events.pop_front();return e;}return keyboard[pointer++];}return address==0x75?ip[pointer++]:gauge[pointer++];}
};inline WireMock Wire;
