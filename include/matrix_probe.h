#pragma once
#include <Arduino.h>
#include <stdint.h>
namespace MatrixProbe {
#if CONFIG_IDF_TARGET_ESP32S3
bool start();bool active();void poll();void stop(bool restore=true);
#else
inline bool start(){return false;}inline bool active(){return false;}inline void poll(){}inline void stop(bool=true){}
#endif
}
