#pragma once
#include <cstdint>
using TickType_t=uint32_t;constexpr TickType_t portMAX_DELAY=0xffffffff;constexpr int pdTRUE=1,pdFALSE=0;inline bool timerTask=false;
