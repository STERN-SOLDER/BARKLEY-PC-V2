#pragma once
#include <stdint.h>

                                                                            
struct AudioRetry {
    uint32_t since=0,wait=0,next=250;
    bool pending=false;
    bool due(uint32_t now) const { return !pending || uint32_t(now-since)>=wait; }
    void defer(uint32_t now) {
        since=now;wait=next;pending=true;
        next=next<2500?next*2:5000;
    }
    void reset() { since=wait=0;next=250;pending=false; }
};
