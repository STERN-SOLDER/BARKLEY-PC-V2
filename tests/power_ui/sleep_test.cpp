#include "sdk.h"
#include "s3_board.h"
#include "status_led.h"
#include "sleep_service.h"
#include "sleep_stats.h"
#include "Wire.h"
#include "wheel_assets_data.h"
#include "sleep_raster.h"
#include "sleep_screen.h"
namespace SystemUI {bool sleeping=false;void sleepScreen(bool on){sleeping=on;}void invalidate(){}}
namespace SystemSettings {bool limit=false;uint8_t ceiling=80;uint8_t chargeCeiling(){return limit?ceiling:0;}bool chargeLimit80(){return limit;}}
namespace SleepStats {unsigned starts=0,finishes=0;void start(const Sample&){++starts;}void observe(bool){}void finish(const Sample&){++finishes;}}
namespace S3Board {void setScreenEnabled(bool){}void applyDisplayPower(bool){}PowerStatus snapshot;const PowerStatus& power(){return snapshot;}void pollEncoder(){}bool usbCableKnown(){return true;}bool usbCableDetected(){return ccMV>180;}bool offOK=true,boost=true,host=true,amp=true,motor=true;void cancelMenuHaptic(){}bool diagnosticUSBHost(bool on){host=on;return offOK;}bool diagnosticAmp(bool on){amp=on;return offOK;}bool diagnosticVibration(bool on){motor=on;return offOK;}bool oledWrite(uint8_t,uint8_t,const uint8_t*,size_t){return true;}bool setBoostAwake(bool on){boost=on;return true;}}
namespace BoardDiagnostics {bool command(const char*){return true;}}
namespace StatusLED {bool black=false;void sleepOff(){black=true;}bool applicationFrame(const Frame& f){assert(!f.first.r&&!f.first.g&&!f.first.b&&!f.second.r&&!f.second.g&&!f.second.b);return black=true;}}
void tick(unsigned n){nowMs+=n;SleepService::poll();}
void arm(){SleepService::begin(0xfe60,0x9300);tick(1);tick(2499);assert(SleepService::armed());}
int main(){
 holds[5]=holds[6]=true;deepHold=true;SleepService::bootRestore();assert(!deepHold&&!holds[5]&&!holds[6]);
 Keypad.held=true;SleepService::begin(0xfe60,0x9300);tick(1000);assert(Keypad.prepares==0&&!SleepService::armed());Keypad.held=false;
 tick(1);tick(199);assert(!SleepService::armed());tick(2);assert(!SleepService::armed());tick(1298);assert(SleepService::armed());
 SleepService::cancel();assert(restoreCalled&&!SleepService::active()&&!SystemUI::sleeping);
                                                                              
                                                                  
 auto prepares=Keypad.prepares;SleepService::begin(1,2);assert(SystemUI::sleeping);tick(1);tick(1800);assert(!SleepService::armed()&&Keypad.prepares==prepares&&pinWrites==0);SleepService::cancel();assert(!SleepService::active()&&!SystemUI::sleeping);for(auto c:tft.pixels)assert(c==0);
 Keypad.held=true;SleepService::begin(1,2);tick(2500);auto finishedFrames=tft.images;tick(100);assert(tft.images==finishedFrames&&!SleepService::armed());SleepService::cancel();Keypad.held=false;
                                                                                   
 SleepService::begin(1,2);auto oldPixels=tft.pixels;S3Board::snapshot.state=S3Board::BatteryState::Valid;S3Board::snapshot.percent=47;++S3Board::snapshot.revision;nowMs+=40;SleepScreen::draw(0);
 assert(tft.pixels!=oldPixels);for(int i=24*320;i<320*240;++i)assert(tft.pixels[i]==oldPixels[i]);SleepService::cancel();
 Keypad.wakeReady=false;SleepService::begin(1,2);tick(1);tick(2499);assert(!SleepService::armed()&&pinWrites==0&&!SystemUI::sleeping);SleepService::cancel();Keypad.wakeReady=true;
 configureFail=true;arm();tick(61);assert(!enteredSleep&&pinWrites==0);SleepService::cancel();configureFail=false;
 S3Board::offOK=false;arm();tick(61);assert(!enteredSleep&&pinWrites==0);SleepService::cancel();S3Board::offOK=true;
 levels[15]=LOW;arm();tick(61);assert(!enteredSleep);SleepService::cancel();levels[15]=HIGH;
                                                         
 nowMs=UINT32_MAX-1000;arm();try{tick(61);assert(false);}catch(SleepEntered&){}
 assert(enteredSleep&&ext0&&holds[5]&&holds[6]&&deepHold&&levels[5]==LOW&&levels[6]==HIGH);
 assert(sdEnded&&wifiOff&&StatusLED::black&&!S3Board::boost&&!S3Board::host&&!S3Board::amp&&!S3Board::motor);
                                                                               
                                                                                   
 wakeCause=ESP_SLEEP_WAKEUP_EXT0;Wire.events={0x8c,0x0c,0x96,0x16,0xa0,0x20};levels[15]=LOW;auto hiddenImages=tft.images;
 try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}assert(tft.images==hiddenImages&&holds[5]&&holds[6]&&deepHold&&SleepStats::finishes==0&&Wire.events.empty());
 ccMV=1000;SystemSettings::limit=true;wakeCause=ESP_SLEEP_WAKEUP_TIMER;Wire.gauge[2]=0xd2;Wire.gauge[3]=0;Wire.gauge[4]=82;
 auto sleptImages=tft.images;try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}assert((Wire.ip[0]&0x10)==0&&timerArmed&&tft.images==sleptImages);
 Wire.gauge[4]=75;ccMV=1000;try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}assert(!(Wire.ip[0]&0x10));
 ccMV=0;try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}
 ccMV=1000;try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}assert((Wire.ip[0]&0x10)&&tft.images==sleptImages);
 levels[15]=LOW;Wire.events={0x90};wakeCause=ESP_SLEEP_WAKEUP_EXT0;SleepService::bootRestore();assert(SleepStats::finishes==1&&!holds[5]&&!holds[6]);
                                                                              
 Keypad.gpio=true;levels[15]=HIGH;arm();Wire.keyboard[1]=2;Wire.keyboard[0x1a]=2;Wire.keyboard[0x24]=32;Wire.keyboard[0x14]=15;
 try{tick(61);assert(false);}catch(SleepEntered&){}
 auto gpioImages=tft.images,gpioFinishes=SleepStats::finishes;wakeCause=ESP_SLEEP_WAKEUP_TIMER;Wire.keyboard[0x11]=0;levels[15]=HIGH;
 try{SleepService::bootRestore();assert(false);}catch(SleepEntered&){}assert(tft.images==gpioImages&&SleepStats::finishes==gpioFinishes&&holds[5]);
                                                                           
 Wire.keyboard[0x11]=2;Wire.keyboard[0x14]=15;levels[15]=LOW;wakeCause=ESP_SLEEP_WAKEUP_EXT0;SleepService::bootRestore();assert(SleepStats::finishes==gpioFinishes+1&&!holds[5]&&!holds[6]&&Wire.keyboard[0x11]==0);
 puts("PASS GPIO recovery sleep:timer stays asleep without display wake; latched Enter wakes even after release; GPIO INT configuration and rail holds preserved");
 puts("PASS actual sleep lifecycle + RGB565 screen:2.5s countdown, cancellation before wake arming, millis rollover, held-Enter guard, cancel/restore, TCA/RTC/MCP failures abort before railoff, INT-low refusal, output/boost/SD/WiFi shutdown, GPIO holds, timer wake and RTC restore without replaying preview");
}
