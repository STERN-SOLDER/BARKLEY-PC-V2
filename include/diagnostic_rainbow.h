#pragma once
#include <stdint.h>
namespace DiagnosticRainbow {
struct RGB { uint8_t r,g,b; };
                                                                       
inline RGB color(uint32_t elapsed) {
    const uint32_t hue=(elapsed%6000u)*1536u/6000u;
    const unsigned sector=hue>>8, part=hue&255;
    const uint8_t up=(part*48u+127u)/255u,down=48-up;
    switch(sector){
    case 0:return {48,up,0};case 1:return {down,48,0};
    case 2:return {0,48,up};case 3:return {0,down,48};
    case 4:return {up,0,48};default:return {48,0,down};
    }
}
}
