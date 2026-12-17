#pragma once
#include "input_rev5.h"
namespace KeyboardTest {
#if CONFIG_IDF_TARGET_ESP32S3
void begin(uint16_t bright,uint16_t dim);void close();void invalidate();void poll();
void matrix(uint8_t raw);bool input(const BPCInput::Event& event);
#else
inline void begin(uint16_t,uint16_t){}inline void close(){}inline void invalidate(){}inline void poll(){}
inline void matrix(uint8_t){}inline bool input(const BPCInput::Event&){return false;}
#endif
}
