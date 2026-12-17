#pragma once
#include "Arduino.h"
struct rmt_obj_t{};struct rmt_data_t{unsigned level0=0,duration0=0,level1=0,duration1=0;};
constexpr int RMT_TX_MODE=0,RMT_MEM_64=0;
inline uint8_t ledBytes[6]={};inline unsigned ledWrites=0;
inline rmt_obj_t* rmtInit(int pin,int,int){assert(pin==21);static rmt_obj_t o;return &o;}inline void rmtSetTick(rmt_obj_t*,int){}
inline bool rmtWriteBlocking(rmt_obj_t*,rmt_data_t* p,int n){assert(n==49);for(int b=0;b<6;++b){ledBytes[b]=0;for(int i=0;i<8;++i)ledBytes[b]=uint8_t((ledBytes[b]<<1)|(p[b*8+i].duration0==8));}++ledWrites;return true;}
