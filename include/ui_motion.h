#pragma once
#include <stdint.h>

                                                                          
                                                                
struct ListMotion {
    int32_t focus = 0, offset = 0;
    int32_t fromFocus = 0, fromOffset = 0;
    int32_t toFocus = 0, toOffset = 0;
    uint32_t started = 0;
    bool moving = false;
    static constexpr uint32_t duration = 140;

    void reset(int selected, int rowHeight, int visibleRows) {
        focus = fromFocus = toFocus = selected * rowHeight * 256;
        const int first = selected >= visibleRows ? selected - visibleRows + 1 : 0;
        offset = fromOffset = toOffset = first * rowHeight * 256;
        moving = false;
    }

    bool sample(uint32_t now) {
        if (!moving) return false;
        const uint32_t elapsed = now - started;
        if (elapsed >= duration) {
            focus = toFocus;
            offset = toOffset;
            moving = false;
            return true;
        }
        const int32_t t = int32_t(elapsed * 256 / duration);
        const int32_t ease = (t * t * (768 - 2 * t)) / 65536;
        focus = fromFocus + (toFocus - fromFocus) * ease / 256;
        offset = fromOffset + (toOffset - fromOffset) * ease / 256;
        return true;
    }

    void target(int selected, int rowHeight, int visibleRows, uint32_t now) {
        const int32_t nextFocus = selected * rowHeight * 256;
        int32_t nextOffset = toOffset;
        if (nextFocus < nextOffset) nextOffset = nextFocus;
        const int32_t lastVisible = nextOffset + (visibleRows - 1) * rowHeight * 256;
        if (nextFocus > lastVisible)
            nextOffset = nextFocus - (visibleRows - 1) * rowHeight * 256;
        if (nextFocus == toFocus && nextOffset == toOffset) return;
        sample(now);
        fromFocus = focus; fromOffset = offset;
        toFocus = nextFocus; toOffset = nextOffset;
        started = now;
        moving = true;
    }
};
