#pragma once
#include <Arduino.h>
namespace SleepService {
#if CONFIG_IDF_TARGET_ESP32S3
void bootRestore();void begin(uint16_t bright,uint16_t dim);void cancel();void poll();
bool active();bool armed();
#else
inline void bootRestore(){}inline void begin(uint16_t,uint16_t){}inline void cancel(){}inline void poll(){}inline bool active(){return false;}inline bool armed(){return false;}
#endif
}
