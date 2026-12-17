#pragma once
#include <stdint.h>
namespace KeyboardHelp {
struct Scroll {
 int target=0,position=0;uint32_t last=0;bool dirty=true;
 void step(int direction,int maximum){target+=direction*36;if(target<0)target=0;if(target>maximum)target=maximum;}
 bool frame(uint32_t now){if(uint32_t(now-last)<30&&!dirty)return false;last=now;if(position!=target){int delta=(target-position)/3;if(!delta)delta=target>position?1:-1;position+=delta;dirty=true;}bool result=dirty;dirty=false;return result;}
};
}
