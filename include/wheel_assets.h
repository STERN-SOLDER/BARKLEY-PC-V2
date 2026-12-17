#pragma once
#include <stdint.h>
namespace WheelAssets {struct Glyph{uint16_t code,width;uint32_t offset;};constexpr int FONT_H=74,FONT_SCALE_H=52,RAIL_W=29,RAIL_H=14;extern const Glyph glyphs[];extern const uint8_t font[],rail[],logo[];}
