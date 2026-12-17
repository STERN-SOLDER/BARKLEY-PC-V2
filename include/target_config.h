#pragma once
#include <stdint.h>
#include <sdkconfig.h>
#if CONFIG_IDF_TARGET_ESP32S3
#define BPC_SHELL_VERSION "0.8.23-s3"
#else
#define BPC_SHELL_VERSION "0.4.1"
#endif
namespace TargetConfig {
#if CONFIG_IDF_TARGET_ESP32S3
constexpr uint16_t CHIP_ID = 9;
constexpr uint32_t SHELL_SIZE = 0x400000;
constexpr uint32_t APP_ADDRESS = 0x410000;
constexpr uint32_t APP_SIZE = 0x400000;
#else
constexpr uint16_t CHIP_ID = 0;
constexpr uint32_t SHELL_SIZE = 0x140000;
constexpr uint32_t APP_ADDRESS = 0x150000;
constexpr uint32_t APP_SIZE = 0x140000;
#endif
}
