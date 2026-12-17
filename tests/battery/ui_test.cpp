namespace SystemUI {void invalidate(){}bool animationActive(){return false;}}
#include "sdk.h"
#include "s3_board.h"
#include "battery_app.h"
#include "sleep_stats.h"
#include "system_settings.h"
#include "network_service.h"
namespace NetworkService{const State& state(){static State s;return s;}}
uint32_t nowMs=10000;bool powered=true;unsigned gfxWrites=0;std::string output;
Gfx tft;bool oledOK=false;uint8_t oledAddress=0x3c;
namespace StatusLED{bool illuminated(){return false;}}
namespace S3Board {bool amplifierEnabled(){return false;}bool usb=false;bool usbCableKnown(){return true;}bool usbCableDetected(){return usb;}bool screenOffByButton(){return false;}PowerStatus p;const PowerStatus& power(){return p;}void pollEncoder(){}}
namespace BatteryService {Control c;Statistics s;const Control& control(){return c;}const Statistics& statistics(){return s;}}
namespace SystemSettings {bool peripheral5VEnabled(){return true;}bool energySaving(){return false;}bool limit=false,fail=false;uint32_t rev=0;uint8_t ceiling=0;uint8_t chargeCeiling(){return ceiling;}bool setChargeCeiling(uint8_t v){if(fail)return false;ceiling=v;limit=v!=0;++rev;return true;}bool chargeLimit80(){return limit;}uint32_t revision(){return rev;}bool setChargeLimit80(bool b){if(fail)return false;limit=b;++rev;return true;}}
namespace SleepStats {Report r;const Report& last(){return r;}}
void draw(){output.clear();BatteryApp::invalidate();BatteryApp::poll();}
int main(){
 S3Board::p.state=S3Board::BatteryState::Valid;S3Board::p.socQ8=75*256;S3Board::p.percent=75;S3Board::p.millivolts=4000;BatteryService::c.confirmed=BatteryService::c.profileConfirmed=true;
 BatteryApp::begin(0xfe60,0x9300);draw();assert(output.find("SAVE BATTERY")!=std::string::npos&&output.find("1125 mAh")!=std::string::npos&&paletteDraws>0);
 BatteryApp::handle(KEY_ENTER);draw();assert(SystemSettings::limit&&output.find("75%")!=std::string::npos);
 SystemSettings::fail=true;BatteryApp::handle(KEY_ENTER);draw();assert(SystemSettings::limit&&output.find("Could not save")!=std::string::npos);SystemSettings::fail=false;
 BatteryApp::handle(KEY_X);draw();assert(output.find("Charges started")!=std::string::npos&&output.find("not full wear cycles")!=std::string::npos);
 BatteryApp::handle(KEY_TAB);draw();assert(output.find("Not measured")!=std::string::npos&&output.find("~1125 mAh")!=std::string::npos);
 BatteryApp::handle(KEY_C);draw();assert(output.find("No completed sleep")!=std::string::npos);
 SleepStats::r.valid=SleepStats::r.batteryValid=true;SleepStats::r.seconds=3661;SleepStats::r.startSOC=75*256;SleepStats::r.endSOC=74*256;draw();assert(output.find("1h 01m 01s")!=std::string::npos);
 BatteryApp::showRate();S3Board::p.rateValid=true;S3Board::p.rateRaw=-50;draw();
 assert(output.find("10.40 % / hour")!=std::string::npos&&output.find("7h 12m")!=std::string::npos);
 S3Board::usb=true;draw();assert(output.find("USB connected")!=std::string::npos&&output.find("7h 12m")==std::string::npos);
 S3Board::usb=false;S3Board::p.rateValid=false;draw();assert(output.find("Battery rate unavailable")!=std::string::npos);
 unsigned writes=gfxWrites;powered=false;BatteryApp::invalidate();BatteryApp::poll(false);BatteryApp::draw();assert(gfxWrites==writes);powered=true;
 assert(BatteryApp::handle(KEY_ESC));BatteryApp::close();writes=gfxWrites;BatteryApp::poll();assert(gfxWrites==writes);
 spriteFail=true;BatteryApp::begin(0xfe60,0x9300);draw();assert(output.find("SAVE BATTERY")!=std::string::npos);BatteryApp::close();
 puts("PASS production BatteryApp: four pages, visible Save checkbox, settings write failure, honest capacity/health, stats labels, sleep seconds, palette/direct fallback and Hall gating");
}
