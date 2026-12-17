#pragma once
#include <Arduino.h>
#include "diagnostics_config.h"
#include "input_rev5.h"
namespace HardwareTest {
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
void begin(uint16_t bright,uint16_t dim,uint8_t textSize=1);
void close();
bool active();
void poll(bool displayAvailable);
void input(const BPCInput::Event& event);
void matrix(uint8_t raw,uint8_t row,uint8_t col);
void invalidate();
#else
inline void begin(uint16_t,uint16_t,uint8_t=1){}
inline void close(){}
inline bool active(){return false;}
inline void poll(bool){}
inline void input(const BPCInput::Event&){}
inline void matrix(uint8_t,uint8_t,uint8_t){}
inline void invalidate(){}
#endif
}
