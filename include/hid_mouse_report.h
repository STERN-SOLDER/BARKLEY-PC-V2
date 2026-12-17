#pragma once
#include <stdint.h>
#include <stddef.h>

namespace HIDMouse {
constexpr unsigned MAX_REPORTS = 8, MAX_BUTTONS = 16;
struct Field { uint16_t offset = 0; uint8_t size = 0; bool signedValue = false; };
struct Report {
    uint8_t id = 0;
    uint16_t bits = 0;
    Field x, y, wheel, pan, buttons[MAX_BUTTONS];
};
struct Layout {
    Report reports[MAX_REPORTS];
    uint8_t count = 0;
    bool reportIDs = false, hasWheel = false, bootFallback = false;
};
struct Event {
    int32_t x = 0, y = 0, wheel = 0, pan = 0;
    uint16_t buttons = 0, buttonMask = 0;
};
enum class Decode { Mouse, OtherReport, ShortPacket };
                                                                                  
bool parse(const uint8_t* descriptor, size_t length, Layout& layout);
void bootLayout(Layout& layout);                                                      
Decode decode(const Layout& layout, const uint8_t* data, size_t length, Event& event);
}
