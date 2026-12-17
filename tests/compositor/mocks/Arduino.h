#pragma once
#include <cstdint>
#include <cstddef>
#include <cassert>
#include <vector>
#include <algorithm>
#define CONFIG_IDF_TARGET_ESP32S3 1
inline bool psramAvailable=true;inline bool psramFound(){return psramAvailable;}
inline unsigned panelDelay=0;inline void delay(unsigned ms){panelDelay+=ms;}
