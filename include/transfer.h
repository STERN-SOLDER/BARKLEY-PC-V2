#pragma once
#include <stdint.h>
namespace Transfer {
void setTheme(uint16_t accent);
bool begin(uint16_t accent);
void stop();
bool poll();                                  
void toggleQR();
bool active();
void refreshDisplay();
}
