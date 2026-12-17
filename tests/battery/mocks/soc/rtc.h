#pragma once
#include <Arduino.h>
inline uint64_t rtc_time_get(){return uint64_t(millis())*1000;}
