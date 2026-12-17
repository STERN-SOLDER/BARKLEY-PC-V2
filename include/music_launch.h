#pragma once
#include <stdint.h>
namespace MusicLaunch {bool active();void begin();void progress(const char* phase,uint8_t percent);void end();}
