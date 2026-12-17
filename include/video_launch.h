#pragma once
#include <stdint.h>
namespace VideoLaunch {bool active();void begin();void progress(const char* phase,uint8_t percent);void end();}
