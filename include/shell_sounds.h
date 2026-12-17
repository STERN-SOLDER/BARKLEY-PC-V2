#pragma once
#include <stdint.h>
namespace ShellSounds {
enum class Effect:uint8_t {None,Encoder,Enter,Success,Cancel};
struct Config {uint8_t enabled=1,volume=35;};
#if CONFIG_IDF_TARGET_ESP32S3
Config config();bool configure(Config);void play(Effect);void poll();void stop();
bool encoderEnabled();void setEncoderEnabled(bool enabled);
#else
inline Config config(){return Config{};}inline bool configure(Config){return false;}
inline void play(Effect){}inline void poll(){}inline void stop(){}
#endif
}
