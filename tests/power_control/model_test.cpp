#include "screen_wake.h"
#include "battery_rate.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <initializer_list>
int main(){
 ScreenWakeGesture g;
 assert(!g.press(15,100));assert(!g.press(15,200));assert(g.press(15,300));
 assert(!g.press(15,400));assert(!g.press(15,1701));assert(!g.press(15,1800));assert(g.press(15,1900));
 assert(!g.press(15,2000));assert(!g.press(5,2050));assert(!g.press(15,2100));assert(!g.press(15,2200));assert(g.press(15,2300));
 g.reset();assert(!g.press(15,0xffffff00));assert(!g.press(15,0xfffffff0));assert(g.press(15,100));
 auto e=BatteryRate::calculate(true,true,-50,50*256,true,false,false);
 assert(e.rateValid&&e.timeValid&&fabs(e.dischargePerHour-10.4f)<.001&&e.seconds>17300&&e.seconds<17310);
 for(int fault=0;fault<5;++fault){e=BatteryRate::calculate(fault!=0,fault!=1,-50,50*256,fault!=2,fault==3,fault==4);assert(!e.rateValid&&!e.timeValid);}
 for(int16_t slope:{int16_t(-1),int16_t(0),int16_t(50)}){e=BatteryRate::calculate(true,true,slope,50*256,true,false,false);assert(!e.timeValid);}
 e=BatteryRate::calculate(true,true,-50,0,true,false,false);assert(e.timeValid&&e.seconds==0);
 puts("PASS wake timeout/interruption/rollover and CRATE signed units, USB/charge/invalid gating, stable-discharge ETA; no current conversion");
}
