#include "Arduino.h"
#include "s3_board.h"
#include "system_settings.h"
#include "system_ui.h"
#include "system_battery.h"
#include "charge_animation.h"
#include "sleep_stats.h"
#include "charge_policy.h"
#include "network_service.h"
#include "clock_service.h"
#include "system_status.h"
namespace InputStatus {uint8_t layer=1;uint8_t mode(){return layer;}}
namespace NetworkService {State n;void begin(){}void poll(){}const State& state(){return n;}void pcHeartbeat(bool){}bool pcConnected(){return false;}}
void pollLidOLED(){}
namespace ClockService {bool serialCommand(const char*){return false;}void text(char* o,size_t n){strlcpy(o,"12:34:56",n);}void date(char* o,size_t n){strlcpy(o,"23.11.2026",n);}}
namespace S3Board {void menuHaptic(){}bool screenOffByButton(){return false;}bool diagnosticAmp(bool){return true;}bool diagnosticUSBHost(bool){return true;}bool setBoostAwake(bool){return true;}bool hapticCommand(const char*){return false;}void armScreenButton(){}PowerStatus status;bool cable=false;unsigned polls=0,stops=0;void poll(){++polls;}void pollEncoder(){}const PowerStatus& power(){return status;}bool usbCableKnown(){return true;}bool usbCableDetected(){return cable;}void cancelMenuHaptic(){}bool diagnosticVibration(bool enabled){if(!enabled)++stops;return true;}}
#include "../../src/system_ui.cpp"
unsigned redraws=0;
int main(){
 SystemUI::gbaFullscreen(true);SystemUI::begin();assert(!SystemUI::popPixels&&!SystemUI::glow);SystemUI::gbaFullscreen(false);
 SystemUI::begin();SystemUI::setRedraw([]{++redraws;});auto& s=S3Board::status;s.state=S3Board::BatteryState::Valid;s.percent=92;s.revision=1;
 std::vector<uint32_t> reference(320*240),cached(320*240);for(unsigned t=0;t<=2600;t+=33){ChargeAnimation::render(reference.data(),t);SystemUI::optimizedRender(cached.data(),t);assert(reference==cached);}
 SystemUI::poll();assert(tft.images==2&&tft.lastImage.size()==318*18);auto noCharger=tft.lastImage;
 SystemUI::poll();assert(tft.images==2);s.chargerValid=true;++s.revision;SystemUI::poll();nowMs+=100;SystemUI::poll();assert(tft.lastImage==noCharger);                           
 S3Board::cable=true;SystemUI::poll();assert(SystemUI::animationActive()&&tft.pops>0);
 for(int i=0;i<26;++i){nowMs+=100;SystemUI::poll();}assert(!SystemUI::animationActive()&&redraws==0&&tft.overlayEnds==1);
 screenOn=false;SystemUI::invalidate();unsigned writes=tft.images;SystemUI::poll();assert(tft.images==writes);screenOn=true;SystemUI::poll();assert(tft.images>writes);
 for(uint8_t layer=1;layer<=3;++layer){InputStatus::layer=layer;nowMs+=100;SystemUI::poll();const uint16_t colors[]={0xfe60,0x56bc,0xbcdf};bool ink=false;for(int y=6;y<13;++y)for(int x=83;x<88;++x)ink|=tft.lastImage[y*318+x]==colors[layer-1];assert(ink);}
                                                                                    
 const unsigned idleWrites=tft.images;for(unsigned i=0;i<20;++i){nowMs+=1000;++s.revision;SystemUI::poll();}assert(tft.images==idleWrites);
 NetworkService::n.apActive=true;nowMs+=400;SystemUI::poll();assert(tft.images==idleWrites+1);auto waiting=tft.lastImage;
 NetworkService::n.apClients=1;nowMs+=400;SystemUI::poll();assert(tft.images==idleWrites+2&&tft.lastImage!=waiting);assert(tft.lastImage[11*318+SystemStatus::AP_X]==0x07e0);
 SystemUI::invalidate();nowMs+=400;SystemUI::poll();assert(tft.images>idleWrites+2);                                      
 assert(SystemSettings::hapticsEnabled());assert(SystemSettings::setHapticsEnabled(false));assert(!SystemSettings::hapticsEnabled()&&!prefBlobs["bpc-system/configv2"].empty()&&S3Board::stops==1);
 prefFail=true;assert(!SystemSettings::setHapticsEnabled(true)&&!SystemSettings::hapticsEnabled());prefFail=false;
 assert(SystemSettings::setChargeLimit80(true)&&SystemSettings::chargeLimit80()&&SystemSettings::chargeCeiling()==80);
 ChargePolicy::State policy;assert(!policy.allow(true,true,79*256,false,false));assert(!policy.allow(true,true,79*256,true,false));assert(policy.allow(true,true,79*256,true,true));assert(!policy.allow(true,true,80*256,true,true));assert(!policy.allow(true,true,75*256,true,true));assert(!policy.allow(true,true,75*256,true,false));assert(policy.allow(true,true,75*256,true,true));assert(!policy.allow(true,false,0,true,true));assert(policy.allow(false,false,0,false,false));
 std::vector<uint32_t> guarded(320*240+2);guarded[0]=0x12345678;guarded.back()=0x87654321;
 for(unsigned t=0;t<=2600;t+=65){ChargeAnimation::render(guarded.data()+1,t);assert(guarded[0]==0x12345678&&guarded.back()==0x87654321);
  for(int y=0;y<240;++y)for(int x=0;x<320;++x){uint16_t bg=x<160?0xf81f:0x001f;auto result=ChargeAnimation::blend(bg,guarded[1+y*320+x]);assert(result!=0);if(t==0||t==2600)assert(result==bg);}
 }
 SystemSettings::setChargeCeiling(80);S3Board::cable=false;nowMs+=400;SystemUI::poll();S3Board::cable=true;nowMs+=400;SystemUI::poll();assert(!SystemUI::animationActive());SystemSettings::setChargeCeiling(0);SystemSettings::setEnergySaving(true);S3Board::cable=false;nowMs+=400;SystemUI::poll();S3Board::cable=true;nowMs+=400;SystemUI::poll();assert(!SystemUI::animationActive());SystemSettings::setEnergySaving(false);
 SystemUI::transferMode(true);SystemUI::invalidate();auto transferWrites=tft.images;auto transferPolls=S3Board::polls;nowMs+=100;SystemUI::poll();assert(tft.images==transferWrites&&S3Board::polls>transferPolls);SystemUI::transferMode(false);nowMs+=100;SystemUI::poll();assert(tft.images>transferWrites);
 SystemUI::gbaFullscreen(true);auto gameWrites=tft.images;for(int i=0;i<10;++i){nowMs+=1000;SystemUI::invalidate();SystemUI::poll();}assert(tft.images==gameWrites&&!SystemUI::animationActive());SystemUI::gbaFullscreen(false);SystemUI::poll();assert(tft.images>gameWrites);
 SystemUI::imageFullscreen(true);auto imageWrites=tft.images;auto imagePolls=S3Board::polls;
 for(int i=0;i<10;++i){nowMs+=1000;SystemUI::invalidate();SystemUI::poll();}
 assert(tft.images==imageWrites&&S3Board::polls>imagePolls&&!SystemUI::animationActive());
 SystemUI::imageFullscreen(false);SystemUI::poll();assert(tft.images>imageWrites);
 SystemUI::listMode(true);auto beforeDate=tft.images;SystemUI::drawDate();assert(tft.images==beforeDate);SystemUI::listMode(false);SystemUI::drawDate();assert(tft.images==beforeDate+1);
 SystemUI::sleepScreen(true);auto sleepWrites=tft.images;auto boardPolls=S3Board::polls;for(int i=0;i<10;++i){nowMs+=100;SystemUI::invalidate();SystemUI::poll();}assert(tft.images==sleepWrites&&S3Board::polls>boardPolls&&!SystemUI::animationActive());SystemUI::sleepScreen(false);SystemUI::poll();assert(tft.images>sleepWrites);
 assert(ChargeAnimation::blend(0x1234,0)==0x1234);assert(ChargeAnimation::blend(0,ChargeAnimation::rgba(255,255,255,255))==0xffff);

 SleepStats::Sample a,b;a.valid=b.valid=true;a.soc=98*256;b.soc=97*256;a.mv=4100;b.mv=4080;
 auto report=SleepStats::calculate(7200,a,b,false);assert(report.estimateValid&&report.remaining==97*7200&&report.seconds==7200);
 assert(!SleepStats::calculate(60,a,b,false).estimateValid);assert(!SleepStats::calculate(7200,a,b,true).estimateValid);b.soc=a.soc;assert(!SleepStats::calculate(7200,a,b,false).estimateValid);
 assert(SystemSettings::peripheral5VEnabled());const auto oldRevision=SystemSettings::revision();
 prefFail=true;assert(!SystemSettings::setPeripheral5VEnabled(false)&&SystemSettings::peripheral5VEnabled()&&SystemSettings::revision()==oldRevision);prefFail=false;
 assert(SystemSettings::setPeripheral5VEnabled(false)&&!SystemSettings::peripheral5VEnabled()&&!SystemSettings::hapticsEnabled());
 assert(prefValues["bpc-system/periph5v"]==0);
 assert(SystemSettings::setPeripheral5VEnabled(true)&&SystemSettings::peripheral5VEnabled());
 puts("PASS actual shared SystemUI/settings: fixed battery region, no '?' at92%, cached/no-display writes, timed plug animation/restore, global NVS haptic/charge80 persistence and failed-write handling; charge80/reconnect/gauge guard, animation bounds and honest sleep estimate gates");
}
