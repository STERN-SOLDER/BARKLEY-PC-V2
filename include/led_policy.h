#pragma once
#include "status_led.h"
namespace LEDPolicy {
inline uint16_t ease(uint32_t now){uint32_t p=now%3200u,t=(p<1600?p:3200-p)*1024/1600;uint32_t smooth=t*t*(3072u-2*t)/(1024u*1024u);return 24+1000u*smooth/1024;}
inline StatusLED::Color hue(unsigned position,unsigned level){
 unsigned p=position%1536,segment=p/256,t=p%256,r=0,g=0,b=0;
 switch(segment){case 0:r=255;g=t;break;case 1:r=255-t;g=255;break;case 2:g=255;b=t;break;case 3:g=255-t;b=255;break;case 4:r=t;b=255;break;default:r=255;b=255-t;}
 return {uint8_t(r*level/255),uint8_t(g*level/255),uint8_t(b*level/255)};
}
inline StatusLED::Frame charge(uint8_t soc,bool finished,uint32_t now){
 unsigned p=soc>80?80:soc;const unsigned scale=finished?1024:ease(now);const unsigned level=StatusLED::MAX_LEVEL*scale/1024;
                                                          
 unsigned r=p<40?255:(80-p)*255/40,g=p<40?p*255/40:255;
 StatusLED::Color c=finished?StatusLED::Color{0,StatusLED::MAX_LEVEL,0}:StatusLED::Color{uint8_t(r*level/255),uint8_t(g*level/255),0};return {c,c};
}
inline StatusLED::Frame idle(uint8_t choice,uint32_t now){
 unsigned level=StatusLED::MAX_LEVEL*ease(now)/1024;StatusLED::Color c;
 switch(choice){case 1:c={uint8_t(level),uint8_t(level*3/5),uint8_t(level/12)};break;case 2:c={uint8_t(level),0,0};break;case 3:c={uint8_t(level*3/4),0,uint8_t(level)};break;case 4:c=hue((now%14000u)*1536u/14000u,StatusLED::MAX_LEVEL);break;default:c={0,uint8_t(level*2/3),uint8_t(level)};}
 return {c,c};
}
}
