#include "sdk.h"
#include "Preferences.h"
#include "Wire.h"
namespace SystemSettings {bool limit=true;uint8_t ceiling=80;uint8_t chargeCeiling(){return limit?ceiling:0;}bool chargeLimit80(){return limit;}}
                                                                               
                                                                             
#include "../../src/battery_service.cpp"
void resetApp(){using namespace BatteryService;record={};policy={};status={};stats={};loaded=dirty=critical=examinedHardware=initiallyEnabled=false;savedPeak=0;savedAt=0;begin();}
void step(bool plugged,unsigned soc,bool valid=true){nowMs+=2000;BatteryService::Sample s;s.valid=valid;s.soc=soc*256;s.millivolts=4000;s.cableKnown=true;s.cable=plugged;BatteryService::update(s);}
bool on(){return Wire.ip[0]&16;}
int main(){
                                                                               
 for(unsigned n=0;n<256;++n){Wire.ip[0]=0x37;Wire.ip[0x23]=n;Wire.ip[0x24]=255-n;Wire.ip[0x22]=2;uint8_t control=0x37;
  assert(BatteryService::configureCurrent(control));assert(Wire.ip[0x23]==(n&~0x20u));assert(Wire.ip[0x24]==(((255-n)&0xe0)|14));assert(Wire.ip[0x22]==2);}
 Wire.writes.clear();Wire.ip[0]=0x37;Wire.ip[0x23]=0xbf;Wire.ip[0x24]=0xd6;Wire.ip[0x22]=2;
 Wire.ignoredWrite=0x24;uint8_t control=0x37;assert(!BatteryService::configureCurrent(control)&&!(Wire.ip[0]&16)&&!BatteryService::control().profileConfirmed);Wire.ignoredWrite=-1;
 Wire.ip[0]=0x37;Wire.ip[0x24]=0xd6;Wire.ip[0x22]=4;control=0x37;assert(!BatteryService::configureCurrent(control));assert(Wire.ip[0x22]==4);Wire.ip[0x22]=2;
 resetApp();Wire.ip[0]=0x37;Wire.ip[0x70]=8;Wire.ip[0x71]=0;Wire.ip[0x24]=0xd6;
                                                                            
 step(true,75);assert(!on()&&BatteryService::statistics().charges==0);
 step(false,75);step(true,75);assert(on()&&BatteryService::statistics().charges==1);
 resetApp();step(true,76);assert(on()&&BatteryService::statistics().charges==1);
 step(true,80);assert(!on()&&BatteryService::control().reconnect&&BatteryService::statistics().limitStops==1);
 assert(BatteryService::statistics().lastStart==75*256&&BatteryService::statistics().lastPeak==80*256&&BatteryService::statistics().totalGain==5*256);
 unsigned writes=ledgerWrites;for(int i=0;i<100;++i)step(true,75);assert(!on()&&ledgerWrites==writes);
 resetApp();step(true,75);assert(!on()&&BatteryService::statistics().charges==1);
 step(false,75);resetApp();step(true,75);assert(on()&&BatteryService::statistics().charges==2);
 mockResetCause=ESP_RST_POWERON;resetApp();step(true,75);assert(on()&&!BatteryService::statistics().durationKnown&&BatteryService::statistics().charges==2);mockResetCause=ESP_RST_SW;
 Wire.fail=true;step(true,80);assert(on()&&!BatteryService::control().confirmed);Wire.fail=false;step(true,75);assert(!on());
 step(true,78);step(true,80);assert(!on()&&BatteryService::statistics().limitStops==2);
                                                                             
 step(false,75);ledgerFail=true;step(true,75);assert(!on()&&!BatteryService::control().storageOK);resetApp();step(true,75);assert(!on());
 ledgerFail=false;step(false,75);step(true,75);assert(on());step(true,74,false);assert(!on());step(true,74);assert(on());
 step(true,80);step(true,70,false);step(true,70);assert(!on());
 SystemSettings::limit=false;step(true,70);assert(on());SystemSettings::limit=true;step(true,70);assert(on());
 step(false,70);step(true,85);assert(!on());
                                                            
 ledgerBlobs["bpc-charge/ledger"][0]^=1;resetApp();step(true,70);assert(!on());
 assert(Wire.ip[0x24]==0xce&&Wire.ip[0x23]==0x9f&&Wire.ip[0x22]==2&&(Wire.ip[0]&~0x10)==0x27);
                                                                          
 SystemSettings::limit=false;Wire.ip[0]=0x37;Wire.ip[0x24]=0xd6;Wire.ignoredWrite=0x24;step(true,70);
 assert(!on()&&!BatteryService::control().profileConfirmed&&BatteryService::control().profileError==253);
 Wire.ignoredWrite=-1;step(true,70);assert(on()&&BatteryService::control().profileConfirmed);
 Wire.ip[0x22]=4;step(true,70);assert(!on()&&BatteryService::control().profileError==252&&Wire.ip[0x22]==4);Wire.ip[0x22]=2;
 const auto& s=BatteryService::statistics();assert(s.charges==1);                                               
 for(uint8_t ceiling:{75,80,90}){
  ledgerBlobs.clear();SystemSettings::ceiling=ceiling;SystemSettings::limit=true;resetApp();Wire.ip[0]=0x37;Wire.ip[0x70]=8;Wire.ip[0x71]=0;
  step(false,ceiling-5);step(true,ceiling-5);assert(on());step(true,ceiling);assert(!on()&&BatteryService::control().ceilingReached&&BatteryService::control().limitPercent==ceiling);
  step(true,ceiling-1);assert(!on()&&BatteryService::control().ceilingReached);resetApp();step(true,ceiling-1);assert(!on()&&BatteryService::control().ceilingReached);
  step(false,ceiling-1);step(true,ceiling-1);assert(on());
 }
 puts("PASS all actual75/80/90 charge ceilings: stop/readback, same-cable hold across SOC jitter/reboot, completed indication, unplug/replug rearm");
 puts("PASS production charge profile:256 reserved-bit patterns, disable-before-configure, failed readback, unchanged voltage, BAT loop/code14 and no fabricated measured current");
 puts("PASS production charge ledger: 80% latch, no 78% restart, app reset, unplug/replug, one count per connection, storage failure, malformed record, gauge recovery, bit4 preservation");
}
