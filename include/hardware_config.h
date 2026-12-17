#pragma once
#include <stdint.h>
#include <sdkconfig.h>

namespace Pins {
#if CONFIG_IDF_TARGET_ESP32S3
                                                                                  
constexpr int SD_CS = 42;
constexpr int SD_MISO = 41;
constexpr int SD_MOSI = 40;
constexpr int SD_SCK = 39;
constexpr uint32_t SD_HZ = 20000000;
constexpr int KEYPAD_SDA = 8;
constexpr int KEYPAD_SCL = 9;
                                                        
constexpr int OLED_SDA = -1;
constexpr int OLED_SCL = -1;
#else
constexpr int SD_CS = 27;
constexpr int SD_MISO = 26;
constexpr int SD_MOSI = 13;
constexpr int SD_SCK = 14;
constexpr uint32_t SD_HZ = 4000000;
                                                        
constexpr int KEYPAD_SDA = 21;
constexpr int KEYPAD_SCL = 22;
constexpr int OLED_SDA = 32;
constexpr int OLED_SCL = 25;
#endif
constexpr uint32_t I2C_HZ = 100000;
}
