#pragma once
#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
namespace USBMouseTest {
bool start();
void poll();
void stop();                                                                             
bool active();
const char* status();
}
#endif
