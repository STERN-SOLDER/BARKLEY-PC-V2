#pragma once
#include <stdint.h>
namespace SleepStats {
struct Sample {bool valid=false,external=false;uint16_t soc=0,mv=0;};
struct Report {uint32_t magic=0;uint64_t seconds=0,remaining=0;uint16_t startSOC=0,endSOC=0,startMV=0,endMV=0;bool valid=false,batteryValid=false,external=false,estimateValid=false;};
inline Report calculate(uint64_t seconds,const Sample& a,const Sample& b,bool external){
 Report r;r.magic=0x53504c31;r.seconds=seconds;r.startSOC=a.soc;r.endSOC=b.soc;r.startMV=a.mv;r.endMV=b.mv;r.valid=true;r.batteryValid=a.valid&&b.valid;r.external=external||a.external||b.external;
 const int delta=int(a.soc)-int(b.soc);
 if(r.batteryValid&&!r.external&&seconds>=1800&&seconds<2592000&&delta>=128){r.remaining=uint64_t(b.soc)*seconds/unsigned(delta);r.estimateValid=true;}return r;
}
#if CONFIG_IDF_TARGET_ESP32S3
void load();void start(const Sample& sample);void observe(bool external);void finish(const Sample& sample);const Report& last();
#else
inline void load(){}inline const Report& last(){static Report r;return r;}
#endif
}
