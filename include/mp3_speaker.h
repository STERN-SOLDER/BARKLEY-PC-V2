#pragma once
#include <stdint.h>
namespace MP3Speaker {
using Reader=int32_t(*)(uint8_t*,int32_t);
constexpr uint32_t RATE=44100;
bool begin(Reader);
bool setPlaying(bool);
void poll();
void stop();
bool ready();bool playing();
const char* error();                                                                    
}
