#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "key_codes.h"

                                                                    
                                                                              
namespace CommandMenu {
enum class Result : uint8_t { None, Cancel, Execute };
void begin(uint32_t now);
                                                                          
                                                           
void resume(uint32_t now);
Result handleKey(KeyCode key, uint32_t now);
bool tick(uint32_t now, bool upHeld, bool downHeld);
const char* selection();
const char* label();
int selectedIndex();
int count();
                                                                              
constexpr int TOP = 77, HEIGHT = 144;
void draw(TFT_eSPI& tft, TFT_eSprite* buffer, uint16_t bright, uint16_t muted,
          uint8_t textSize = 1);
}
