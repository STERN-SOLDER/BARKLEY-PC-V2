#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "battery_service.h"
#include "charge_policy.h"
#include "system_settings.h"
#include "power_i2c.h"
#include <Preferences.h>
#include <Wire.h>
#include <esp_private/esp_clk.h>
#include <soc/rtc.h>
#include <esp_system.h>
#include <stddef.h>
#include <string.h>
namespace BatteryService {
namespace {
                                                                                 
                                                                                    
struct Record {
 uint32_t magic,version,connections,charges,limitStops;
 uint64_t totalGain,startTick,lastSeconds;
 uint32_t calibration;
 uint16_t startSOC,peakSOC,lastStart,lastPeak;
 uint8_t known,cable,armed,locked,counted,stopped,lastValid,reserved;
 uint32_t checksum;
};
Record record;ChargePolicy::State policy;Control status;Statistics stats;
bool loaded=false,dirty=false,critical=false,examinedHardware=false,initiallyEnabled=false;
uint16_t savedPeak=0;uint32_t savedAt=0;
uint32_t checksum(const Record& r){uint32_t h=2166136261u;auto p=reinterpret_cast<const uint8_t*>(&r);for(size_t i=0;i<offsetof(Record,checksum);++i)h=(h^p[i])*16777619u;return h;}
void increment(uint32_t& v){if(v!=UINT32_MAX)++v;}
uint8_t read(uint8_t address,uint8_t reg,uint8_t* out,uint8_t n){return PowerI2C::read(address,reg,out,n);}
                                                                               
uint8_t writeVerified(uint8_t reg,uint8_t value){
 Wire.beginTransmission(0x75);Wire.write(reg);Wire.write(value);uint8_t e=Wire.endTransmission(true);if(e)return e;
 uint8_t actual=0;e=read(0x75,reg,&actual,1);return e?e:(actual==value?0:253);
}
bool configureCurrent(uint8_t& control){
 uint8_t loop=0,current=0,voltage=0;
 status.profileError=read(0x75,0x23,&loop,1);if(!status.profileError)status.profileError=read(0x75,0x24,&current,1);
 if(!status.profileError)status.profileError=read(0x75,0x22,&voltage,1);
 status.loopRegister=loop;status.currentRegister=current;status.profileConfirmed=false;
 if(status.profileError)return false;
                                                                         
                                                                               
 if(voltage&0x0c){status.profileError=252;return false;}
 const uint8_t wantedLoop=loop&uint8_t(~0x20),wantedCurrent=(current&0xe0)|CURRENT_CODE;
 if(loop!=wantedLoop||current!=wantedCurrent){
                                                                                
                                                                            
  if(control&0x10){const uint8_t off=control&uint8_t(~0x10);status.profileError=writeVerified(0,off);if(status.profileError)return false;control=off;}
  status.profileError=writeVerified(0x24,wantedCurrent);if(status.profileError)return false;
  status.profileError=writeVerified(0x23,wantedLoop);if(status.profileError)return false;
  status.currentRegister=wantedCurrent;status.loopRegister=wantedLoop;
  Serial.printf("Charge profile: target1C=1500mA; BAT CC selected; current code14 (map1450mA); CELL CURRENT NOT MEASURED; reg23=%02X reg24=%02X\r\n",wantedLoop,wantedCurrent);
 }
 status.profileConfirmed=true;return true;
}
void mark(bool urgent=true){dirty=true;critical|=urgent;}
void mirrorPolicy(){uint8_t a=policy.known,b=policy.cable,c=policy.armed,d=policy.hold;if(record.known!=a||record.cable!=b||record.armed!=c||record.locked!=d){record.known=a;record.cable=b;record.armed=c;record.locked=d;mark();}}
bool save(){
 if(!dirty)return status.storageOK;record.checksum=checksum(record);Preferences p;bool ok=false;
 if(p.begin("bpc-charge",false)){ok=p.putBytes("ledger",&record,sizeof(record))==sizeof(record);p.end();}
 status.storageOK=ok;if(ok){dirty=critical=false;savedPeak=record.peakSOC;savedAt=millis();}return ok;
}
uint64_t elapsed(){uint64_t now=rtc_time_get();if(!record.calibration||now<record.startTick)return 0;uint64_t ticks=now-record.startTick;uint64_t us=(ticks>>19)*record.calibration+((ticks&0x7ffff)*record.calibration>>19);return us/1000000;}
void snapshot(bool end){if(!record.counted)return;record.lastValid=1;record.lastStart=record.startSOC;record.lastPeak=record.peakSOC;if(!record.stopped)record.lastSeconds=elapsed();if(end)record.stopped=1;mark();}
void publish(){
 stats.connections=record.connections;stats.charges=record.charges;stats.limitStops=record.limitStops;stats.totalGain=record.totalGain;
 stats.lastStart=record.lastStart;stats.lastPeak=record.lastPeak;stats.lastSeconds=record.counted&&!record.stopped?elapsed():record.lastSeconds;
 stats.durationKnown=!record.reserved;stats.lastValid=record.lastValid;stats.active=record.counted&&!record.stopped;++stats.revision;++status.revision;
}
}
void begin(){
 if(loaded)return;memset(&record,0,sizeof(record));Preferences p;
 bool ok=false;if(p.begin("bpc-charge",true)){ok=p.getBytesLength("ledger")==sizeof(record)&&p.getBytes("ledger",&record,sizeof(record))==sizeof(record);p.end();}
 ok=ok&&record.magic==0x43484731&&record.version==1&&record.checksum==checksum(record)&&record.known<=1&&record.cable<=1&&record.armed<=1&&record.locked<=1&&record.counted<=1&&record.stopped<=1&&record.lastValid<=1&&record.startSOC<=25600&&record.peakSOC<=25600;
 if(!ok){memset(&record,0,sizeof(record));record.magic=0x43484731;record.version=1;}
 policy.known=record.known;policy.cable=record.cable;policy.armed=record.armed;policy.hold=record.locked;savedPeak=record.peakSOC;savedAt=millis();loaded=true;
 const auto reset=esp_reset_reason();if(record.counted&&reset!=ESP_RST_SW&&reset!=ESP_RST_DEEPSLEEP){record.reserved=1;record.stopped=1;mark();}
 publish();
}
const Control& control(){begin();return status;}
const Statistics& statistics(){begin();return stats;}
void update(const Sample& input){
 begin();status.limitPercent=SystemSettings::chargeCeiling();status.limit80=status.limitPercent!=0;status.cableKnown=input.cableKnown;status.cable=input.cable;
 bool wasKnown=policy.known,wasCable=policy.cable,wasHeld=policy.hold;
 bool allow=policy.allow(status.limitPercent,input.valid,input.soc,input.cableKnown,input.cable);
 bool newConnection=input.cableKnown&&input.cable&&(!wasKnown||!wasCable);
 bool detached=input.cableKnown&&!input.cable&&wasKnown&&wasCable;
 if(detached)snapshot(true);
 if(newConnection){increment(record.connections);record.counted=0;record.stopped=0;record.reserved=0;record.startSOC=record.peakSOC=0;record.startTick=0;record.calibration=0;mark();}
 uint8_t before=0,after=0,flags=0,full=0;status.error=read(0x75,0,&before,1);
 if(!status.error&&!examinedHardware){initiallyEnabled=(before&0x10)!=0;examinedHardware=true;
                                                                             
                                                                         
  if(status.limit80&&wasKnown&&wasCable&&!policy.fresh&&!initiallyEnabled){policy.hold=true;allow=false;}
 }
 if(!status.error){if(!configureCurrent(before))allow=false;}else {status.profileConfirmed=false;status.profileError=status.error;allow=false;}
 if(input.valid&&record.counted&&((!wasHeld&&status.limit80&&input.soc>=uint16_t(status.limitPercent)*256)||allow)&&input.soc>record.peakSOC){record.totalGain+=input.soc-record.peakSOC;record.peakSOC=input.soc;record.lastPeak=record.peakSOC;mark(false);}
 bool reached=status.limit80&&input.valid&&input.soc>=uint16_t(status.limitPercent)*256&&!wasHeld&&input.cableKnown&&input.cable;
 if(reached){increment(record.limitStops);snapshot(true);mark();}
 if(policy.hold!=wasHeld&&status.limit80)snapshot(true);
 mirrorPolicy();
                                                                                  
 if(allow&&critical&&status.limit80&&!save())allow=false;
 status.held=!allow;status.reconnect=status.limit80&&policy.hold;status.ceilingReached=status.reconnect&&((record.counted&&record.peakSOC>=uint16_t(status.limitPercent)*256)||(input.valid&&input.soc>=uint16_t(status.limitPercent)*256));
 if(!status.error){uint8_t desired=allow?uint8_t(before|0x10):uint8_t(before&~0x10);
  if(desired!=before){Wire.beginTransmission(0x75);Wire.write(uint8_t(0));Wire.write(desired);status.error=Wire.endTransmission(true);}
  if(!status.error)status.error=read(0x75,0,&after,1);status.confirmed=!status.error&&after==desired;
 }else status.confirmed=false;
 bool charging=!read(0x75,0x70,&flags,1)&&!read(0x75,0x71,&full,1)&&(flags&8)&&!(full&8);
 if(allow&&status.confirmed&&input.cableKnown&&input.cable&&input.valid&&charging){
  if(!record.counted){record.counted=1;record.stopped=0;record.startSOC=record.peakSOC=input.soc;record.startTick=rtc_time_get();record.calibration=esp_clk_slowclk_cal_get();increment(record.charges);snapshot(false);mark();}
  if(record.stopped){record.stopped=0;record.startTick=rtc_time_get();record.calibration=esp_clk_slowclk_cal_get();mark();}
  if(input.soc>record.peakSOC){record.totalGain+=input.soc-record.peakSOC;record.peakSOC=input.soc;record.lastPeak=record.peakSOC;mark(false);}
 }else if(record.counted&&!record.stopped&&(status.held||!charging)){snapshot(true);}
 if(critical||(dirty&&(record.peakSOC>=uint32_t(savedPeak)+256||uint32_t(millis()-savedAt)>=300000)))save();
 publish();
}
void readAndUpdate(bool cableKnown,bool cable){
 Sample s;s.cableKnown=cableKnown;s.cable=cable;uint8_t v[2]={},q[2]={};
 s.valid=!read(0x36,2,v,2)&&!read(0x36,4,q,2);s.millivolts=uint32_t(uint16_t(v[0])<<8|v[1])*5/64;s.soc=uint16_t(q[0])<<8|q[1];
 s.valid=s.valid&&s.millivolts>=2500&&s.millivolts<=4500&&s.soc<=25600;update(s);
}
}
#endif
