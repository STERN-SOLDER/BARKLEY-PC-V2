#pragma once
#include <deque>
#include <cstdint>
#include "Wire.h"
extern std::deque<int> keyEvents;
struct Adafruit_TCA8418 { bool begin(uint8_t,TwoWire*){return true;}bool matrix(uint8_t r,uint8_t c){return r==4&&c==6;}void flush(){keyEvents.clear();}int available(){return keyEvents.size();}int getEvent(){int a=keyEvents.front();keyEvents.pop_front();return a;} };
