#pragma once
#include <stdint.h>
#include <math.h>
                                                                              
namespace BatteryRate {
struct Estimate {bool rateValid=false,timeValid=false;float dischargePerHour=0;uint32_t seconds=0;};
inline Estimate calculate(bool gaugeValid,bool crateValid,int16_t crate,uint16_t socQ8,
                          bool cableKnown,bool cable,bool charging){
 Estimate e;
 if(!gaugeValid||!crateValid||!cableKnown||cable||charging||socQ8>25600)return e;
 e.rateValid=true;e.dischargePerHour=-float(crate)*0.208f;
                                                                                
 if(e.dischargePerHour<0.5f)return e;
 const float seconds=(socQ8/256.f)*3600.f/e.dischargePerHour;
 if(!isfinite(seconds)||seconds<0||seconds>7.f*86400.f)return e;
 e.timeValid=true;e.seconds=uint32_t(seconds);return e;
}
}
