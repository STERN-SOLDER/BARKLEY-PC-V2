#pragma once
#include <Arduino.h>
#include "input_rev5.h"
namespace NetworkApp {
#if CONFIG_IDF_TARGET_ESP32S3
void begin(uint16_t light,uint16_t dim);void close();void invalidate();void poll(bool visible=true);void draw();bool editing();bool input(const BPCInput::Event& event);
#else
inline void begin(uint16_t,uint16_t){}inline void close(){}inline void invalidate(){}inline void poll(bool=true){}inline void draw(){}inline bool editing(){return false;}inline bool input(const BPCInput::Event&){return false;}
#endif
}
