#pragma once
#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
namespace USBStorageTest {
bool start();
void stop();
void poll();
bool active();
const char* status();
}
#endif
