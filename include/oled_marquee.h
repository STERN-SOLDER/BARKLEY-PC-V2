#pragma once
#include <stdint.h>
#include <algorithm>

                                                                          
class OLEDMarquee {
    uint32_t start=0;
    int distance=0;uint32_t step=45;
public:
    void reset(int width,uint32_t now,int viewport=128,uint32_t pixelMs=45){distance=std::max(0,width-viewport);start=now;step=std::max(1U,pixelMs);}
    int offset(uint32_t now)const {
        if(!distance)return 0;
        constexpr uint32_t pause=1100;
        const uint32_t travel=uint32_t(distance)*step;
        const uint64_t cycle=2ULL*(pause+travel);
        const uint64_t t=uint32_t(now-start)%cycle;
        if(t<pause)return 0;
        if(t<pause+travel)return int((t-pause)/step);
        if(t<2ULL*pause+travel)return distance;
        return distance-int((t-2ULL*pause-travel)/step);
    }
};
