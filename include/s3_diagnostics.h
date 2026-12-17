#pragma once
#include <Arduino.h>
#include "diagnostics_config.h"
#if CONFIG_IDF_TARGET_ESP32S3
namespace BoardDiagnostics {
#if BPC_ENABLE_DIAGNOSTICS
void begin();
void poll();
void report();
bool command(const char* value);
void keyEvent(uint8_t row, uint8_t column, bool down);
void matrixEvent(uint8_t raw, uint8_t row, uint8_t column);
bool inputCapture();
bool visualActive();
bool activeTest();
bool takeRedraw();
unsigned lineCount();
const char* line(unsigned index);
#else
inline void begin() {}
inline void poll() {}
inline void report() {}
inline bool command(const char*) { return false; }
inline void keyEvent(uint8_t, uint8_t, bool) {}
inline void matrixEvent(uint8_t, uint8_t, uint8_t) {}
inline bool inputCapture() { return false; }
inline bool visualActive() { return false; }
inline bool activeTest() { return false; }
inline bool takeRedraw() { return false; }
inline unsigned lineCount() { return 0; }
inline const char* line(unsigned) { return ""; }
#endif
}
#endif
