#pragma once
#include <stdint.h>
namespace BatteryService {
constexpr uint16_t RATED_MAH=1500;                                             
                                                                         
                                                                         
                                                                                
constexpr uint16_t REQUESTED_MA=1500,CODE_MA=1450;
constexpr uint8_t CURRENT_CODE=14;
struct Sample {bool valid=false,cableKnown=false,cable=false;uint16_t soc=0,millivolts=0;};
struct Control {bool limit80=false,held=false,confirmed=false,reconnect=false,cableKnown=false,cable=false,storageOK=true,profileConfirmed=false,ceilingReached=false;uint8_t limitPercent=0,error=0,profileError=0,loopRegister=0,currentRegister=0;uint32_t revision=0;};
struct Statistics {uint32_t connections=0,charges=0,limitStops=0;uint16_t lastStart=0,lastPeak=0;uint64_t lastSeconds=0,totalGain=0;bool lastValid=false,active=false,durationKnown=true;uint32_t revision=0;};
void begin();void update(const Sample& sample);void readAndUpdate(bool cableKnown,bool cable);
const Control& control();const Statistics& statistics();
}
