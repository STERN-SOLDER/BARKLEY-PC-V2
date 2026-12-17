#pragma once
#include <stdint.h>
namespace KeyboardBackend {
enum class Mode : uint8_t { GPIO=1, FIFO=2, Automatic=3 };
constexpr uint32_t VERIFY_MS=2500;
inline bool valid(uint8_t n){return n>=1&&n<=3;}
inline const char* name(Mode m){return m==Mode::FIFO?"FIFO":m==Mode::Automatic?"AUTO":"GPIO";}
inline const char* value(Mode m){return m==Mode::FIFO?"fifo":m==Mode::Automatic?"auto":"gpio";}
inline const char* warning(){return "Changing the scanner mode may stop keyboard input if that mode does not work on your device. To recover, connect PuTTY and run keypad gpio or keypad fifo. Use keypad auto for automatic selection. The selection is saved and survives restart.";}
}
