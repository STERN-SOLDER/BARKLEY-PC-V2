#include <Arduino.h>
#include "sleep_stats.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include <Preferences.h>
#include <esp_private/esp_clk.h>
#include <soc/rtc.h>
namespace SleepStats {
namespace {
RTC_DATA_ATTR uint64_t startTick=0;RTC_DATA_ATTR uint32_t calibration=0;
RTC_DATA_ATTR uint16_t firstSOC=0,firstMV=0;RTC_DATA_ATTR bool firstValid=false,externalObserved=false;
Report report;
}
void load(){Preferences p;if(p.begin("bpc-sleep",true)){Report stored;if(p.getBytesLength("last")==sizeof(stored)&&p.getBytes("last",&stored,sizeof(stored))==sizeof(stored)&&stored.magic==0x53504c31&&stored.startSOC<=25600&&stored.endSOC<=25600)report=stored;p.end();}}
void start(const Sample& sample){firstSOC=sample.soc;firstMV=sample.mv;firstValid=sample.valid;externalObserved=sample.external;startTick=rtc_time_get();calibration=esp_clk_slowclk_cal_get();}
void observe(bool external){externalObserved|=external;}
void finish(const Sample& sample){
 const uint64_t now=rtc_time_get();if(!calibration||now<startTick)return;
 uint64_t ticks=now-startTick;uint64_t us=(ticks>>19)*calibration+((ticks&0x7ffff)*calibration>>19);
 Sample first;first.soc=firstSOC;first.mv=firstMV;first.valid=firstValid;
 report=calculate(us/1000000,first,sample,externalObserved);Preferences p;if(p.begin("bpc-sleep",false)){p.putBytes("last",&report,sizeof(report));p.end();}
}
const Report& last(){return report;}
}
#endif
