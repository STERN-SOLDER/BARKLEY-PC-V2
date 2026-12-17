#pragma once
#include "wheel_menu.h"
namespace WheelMenu {
inline WheelRaster::Model lastFrame;inline unsigned frames=0;
inline void (*observe)(const WheelRaster::Model&)=nullptr;
void begin(){}void leave(){}
void drawPrepared(const WheelRaster::Model& m,int,int,int,int){lastFrame=m;++frames;if(observe)observe(m);}
}
