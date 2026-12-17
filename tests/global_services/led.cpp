#include "Arduino.h"
#include "system_settings.h"
#include "s3_board.h"
#include "led_policy.h"
#include "esp32-hal-rmt.h"
struct SerialMock{void println(const char*){}};SerialMock Serial;
namespace SystemSettings {Config c;const Config& get(){return c;}bool energySaving(){return c.energySaving;}bool peripheral5VEnabled(){return true;}uint32_t revision(){return c.ledLevel;}}
namespace S3Board {PowerStatus p;BatteryService::Control ctl;bool cable=true;const PowerStatus& power(){return p;}const ChargeControl& chargeControl(){return ctl;}bool usbCableKnown(){return true;}bool usbCableDetected(){return cable;}bool inspectMCP(MCPState&){return false;}}
#include "../../src/status_led.cpp"
void tick(){nowMs+=33;StatusLED::poll();}
int main(){
 SystemSettings::c.ledLevel=5;SystemSettings::c.energySaving=true;StatusLED::begin();for(int n:ledBytes)assert(!n);StatusLED::applicationFrame({{30,20,10},{30,20,10}});for(int n:ledBytes)assert(!n);assert(!StatusLED::testColor(255,0,0));
 SystemSettings::c.energySaving=false;S3Board::p.state=S3Board::BatteryState::Valid;S3Board::p.chargerValid=S3Board::p.charging=true;S3Board::p.percent=0;S3Board::ctl.confirmed=true;tick();assert(ledBytes[1]>0&&!ledBytes[0]&&!ledBytes[2]);       
 S3Board::p.percent=80;tick();assert(ledBytes[0]>0&&!ledBytes[1]&&!ledBytes[2]);S3Board::ctl.held=S3Board::ctl.ceilingReached=true;S3Board::p.percent=79;tick();assert(ledBytes[0]==StatusLED::MAX_LEVEL&&!ledBytes[1]);
 S3Board::cable=false;tick();assert(ledBytes[0]==20&&ledBytes[1]==30&&ledBytes[2]==10);                                         
 StatusLED::endTest();SystemSettings::c.idleLED=2;tick();assert(!ledBytes[0]&&ledBytes[1]>0&&!ledBytes[2]);
 for(int choice=0;choice<5;++choice)for(uint32_t ms=0;ms<15000;ms+=13){auto f=LEDPolicy::idle(choice,ms);for(auto c:{f.first,f.second})assert(c.r<=StatusLED::MAX_LEVEL&&c.g<=StatusLED::MAX_LEVEL&&c.b<=StatusLED::MAX_LEVEL);}
 for(unsigned soc=0;soc<=100;++soc){auto f=LEDPolicy::charge(soc,false,1600);assert(f.first.r<=StatusLED::MAX_LEVEL&&f.first.g<=StatusLED::MAX_LEVEL&&!f.first.b);if(soc>=80)assert(!f.first.r&&f.first.g==StatusLED::MAX_LEVEL);}
 for(unsigned level=1;level<=5;++level){SystemSettings::c.ledLevel=level;assert(StatusLED::testColor(255,255,255));for(int n:ledBytes)assert(n==int(SystemSettings::ledPercent(level)*255/100));}StatusLED::endTest();
 StatusLED::gameMode(true);unsigned writes=ledWrites;tick();tick();assert(ledWrites==writes);for(int n:ledBytes)assert(!n);StatusLED::gameMode(false);
 SystemSettings::c.energySaving=true;tick();for(int n:ledBytes)assert(!n);StatusLED::sleepOff();SystemSettings::c.energySaving=false;tick();for(int n:ledBytes)assert(!n);
 puts("PASS actual two-pixel RMT LED driver: no boot flash in energy mode, all outputs overridden OFF, charge gradient/priority, completion survives SOC jitter, unplug restores requested style/application, five styles, five shared1–15% brightness levels, GBA hard OFF, sleep OFF");
}
