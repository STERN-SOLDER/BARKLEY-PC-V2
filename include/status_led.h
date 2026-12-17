#pragma once
#include <stdint.h>

namespace StatusLED {
                                                             
constexpr uint8_t MAX_LEVEL=38;
struct Color {
    uint8_t r,g,b;
    constexpr Color(uint8_t red=0,uint8_t green=0,uint8_t blue=0):r(red),g(green),b(blue){}
};
struct Frame { Color first,second; };
inline bool equal(const Frame& a,const Frame& b) {
    return a.first.r==b.first.r&&a.first.g==b.first.g&&a.first.b==b.first.b&&
           a.second.r==b.second.r&&a.second.g==b.second.g&&a.second.b==b.second.b;
}

                                                                             
struct Pattern {
    bool missing=false,green=false;
    uint32_t greenAt=0,breathAt=0;
    void updated(uint32_t now){green=true;greenAt=now;}
    Frame render(uint32_t now) const {
        if(green&&uint32_t(now-greenAt)<2400u) {
            Frame f;
            const unsigned slot=uint32_t(now-greenAt)/200u%4u;
            if(slot==0)f.first.g=MAX_LEVEL;
            if(slot==2)f.second.g=MAX_LEVEL;
            return f;
        }
        if(missing)return {{MAX_LEVEL,0,0},{MAX_LEVEL,0,0}};
        const uint32_t phase=uint32_t(now-breathAt)%4000u;
        const uint32_t ramp=phase<2000u?phase:4000u-phase;
        const uint32_t t=ramp*1024u/2000u;
        const uint32_t ease=t*t*(3072u-2u*t)/(1024u*1024u);
        const uint8_t level=2u+(MAX_LEVEL-2u)*ease/1024u;
        const Color sky={0,uint8_t(level*2u/3u),level};
        return {sky,sky};
    }
};

void gameMode(bool enabled);
void sleepOff();
void begin();
void poll();
void startupComplete();
bool illuminated();                                                             
void sdMountResult(bool mounted);
                                                                                    
bool testColor(uint8_t r,uint8_t g,uint8_t b);
                                                                             
bool applicationFrame(const Frame& frame);
void endTest();
}
