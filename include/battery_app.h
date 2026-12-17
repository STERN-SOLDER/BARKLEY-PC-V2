#pragma once
#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "key_codes.h"
namespace BatteryApp {
void begin(uint16_t bright,uint16_t dim);
void showRate();
void close();void invalidate();void draw();void poll(bool visible=true);
bool handle(KeyCode key);                               
}
#endif
