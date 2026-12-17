from pathlib import Path
import subprocess, tempfile, os
r=Path(__file__).resolve().parents[2]
hardware=(r/'src/hardware.cpp').read_text()
shell=(r/'src/main.cpp').read_text()
def block(source,signature):
    a=source.index(signature);i=source.index('{',a);depth=1;j=i+1
    while depth:
        depth+=(source[j]=='{')-(source[j]=='}');j+=1
    return source[a:j]
prelude=r'''
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cassert>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include "lid_oled_raster.h"
#include "clock_protocol.h"
#include "input_rev5.h"
uint32_t nowMs=1000;uint32_t millis(){return nowMs;}
size_t strlcpy(char* out,const char* in,size_t n){size_t len=strlen(in);if(n){size_t z=std::min(n-1,len);memcpy(out,in,z);out[z]=0;}return len;}
constexpr int SSD1306_SWITCHCAPVCC=2;
bool oledOK=true;uint8_t oledAddress=0x3c;
bool tftReady=true;struct {std::vector<bool> commands;void panelSleep(bool enabled){commands.push_back(enabled);}}tft;
struct {std::array<uint8_t,512> pixels{};uint8_t* getBuffer(){return pixels.data();}bool begin(int,uint8_t,bool,bool){return true;}void clearDisplay(){pixels.fill(0);}}display;
namespace S3Board {
 bool open=true,ack=true,manualOff=false;unsigned calls=0;std::vector<uint8_t> lastCommand;
 bool ready(){return true;}bool displaySupplyEnabled(){return open&&!manualOff;}bool physicalDisplaySupplyEnabled(){return open;}bool screenOffByButton(){return manualOff;}
 bool oledProbe(uint8_t){++calls;return ack;}
 bool oledWrite(uint8_t,uint8_t kind,const uint8_t* p,size_t n){++calls;if(!kind)lastCommand={p,p+n};return ack;}
 enum class BatteryState{Valid,Checking};struct PowerStatus{BatteryState state=BatteryState::Valid;uint8_t percent=87;uint32_t revision=1;};PowerStatus status;const PowerStatus& power(){return status;}
}
namespace ClockService {uint64_t epoch=1796006400000ULL;uint64_t nowMillis(){return epoch;}void text(char* p,size_t n){strlcpy(p,"12:34:56",n);}void date(char* p,size_t n){strlcpy(p,"30.11.2026",n);}}
void pollLidOLED();bool presentOLED(bool force=false);
'''
state=hardware[hardware.index('bool lidOLED='):hardware.index('bool initOLED()')]
checks=r'''
int main(){
 // Bounded real serial parser: rejects timestamps/offsets/zones and pasted prefixes.
 ClockProtocol::Request req;assert(ClockProtocol::parse("time sync 1796006400000 60 Europe/Zurich",req)&&req.millis==1796006400000ULL&&req.offset==60&&!strcmp(req.zone,"Europe/Zurich"));
 assert(ClockProtocol::parse("time sync 1796006400000 -840 Local",req)&&req.offset==-840);
 for(auto s:{"time sync 0 0 UTC","time sync 1796006400000 841 UTC","time sync 1796006400000 -841 UTC","time sync 17960064000000 0 UTC","time sync 1796006400000 60 Europe/Zurich extra","prefix time sync 1796006400000 0 UTC","time sync 1796006400000 0 UTC;reboot","time sync 1796006400000 0 ","time sync 1796006400000 x UTC"})assert(!ClockProtocol::parse(s,req));
 for(size_t n=0;n<44;++n){std::string prefix=std::string("time sync 1796006400000 60 Europe/Zurich").substr(0,n);ClockProtocol::parse(prefix.c_str(),req);}
 std::array<uint8_t,514> bounded;bounded.fill(0xa5);LidOLEDRaster::render(bounded.data()+1,"--:--:--","--.--.----",false,255);assert(bounded.front()==0xa5&&bounded.back()==0xa5);
 auto original=display.pixels;for(size_t i=0;i<512;++i)display.pixels[i]=i;original=display.pixels;
 pollLidOLED();assert(S3Board::calls==0&&display.pixels==original);
 S3Board::open=false;pollLidOLED();assert(lidOLED&&haveSavedOLED&&memcmp(savedOLED,original.data(),512)==0);
 std::array<uint8_t,512> expected;LidOLEDRaster::render(expected.data(),"12:34:56","30.11.2026",true,87);assert(display.pixels==expected);
 auto count=S3Board::calls;pollLidOLED();assert(S3Board::calls==count); // no idle OLED transfers
 ClockService::epoch+=1000;pollLidOLED();assert(S3Board::calls==count); // unchanged pixels stay cached
 S3Board::status.percent=45;++S3Board::status.revision;pollLidOLED();assert(S3Board::calls>count);
#ifndef STERN_GBA_MEMORY
 display.pixels.fill(0x5a);auto app=display.pixels;presentOLED();assert(display.pixels!=app);S3Board::open=true;pollLidOLED();assert(!lidOLED&&display.pixels==app);
#else
 S3Board::open=true;pollLidOLED();assert(!lidOLED&&S3Board::lastCommand==std::vector<uint8_t>({0xae,0x8d,0x10}));
#endif
 // OLED missing at a cold closed-lid boot: bounded retries, then successful init.
 lidOLED=false;oledOK=false;S3Board::open=false;S3Board::ack=false;nowMs+=1000;pollLidOLED();count=S3Board::calls;pollLidOLED();assert(S3Board::calls==count&&!lidOLED);
 nowMs+=250;S3Board::ack=true;pollLidOLED();assert(oledOK&&lidOLED);
 // Transfer failure is throttled; neither LCD nor GPIO16 is driven here.
 S3Board::ack=false;S3Board::status.percent=32;++S3Board::status.revision;pollLidOLED();assert(lidWriteFailed);count=S3Board::calls;pollLidOLED();assert(S3Board::calls==count);nowMs+=250;S3Board::ack=true;pollLidOLED();assert(!lidWriteFailed);
 // FPC4 uses the same OLED clock view, while panel commands run once per edge.
 S3Board::open=true;pollLidOLED();auto panelCount=tft.commands.size();
 S3Board::manualOff=true;nowMs+=1000;pollLidOLED();assert(lidOLED&&tft.commands.size()==panelCount+1&&tft.commands.back());
 pollLidOLED();assert(tft.commands.size()==panelCount+1);
 S3Board::manualOff=false;pollLidOLED();assert(!lidOLED&&tft.commands.size()==panelCount+2&&!tft.commands.back());
 S3Board::open=false;S3Board::manualOff=true;pollLidOLED();assert(tft.commands.size()==panelCount+2); // never command an unpowered TFT
 S3Board::manualOff=false;S3Board::open=true;pollLidOLED();
 puts("PASS actual closed-lid/FPC4 OLED: clock/date/battery + crossed TFT icon, once-per-edge panel sleep/wake, physical Hall priority, original content restore, GBA OLED off on reopen, absent/failed transport retry bounds, byte guards and no idle transfers; strict time protocol bounds");
}
'''
                                                                                 
                                                                                         
start=shell.index('if (key == KEY_TAB) {',shell.index('// TAB is displayed'))
tab=block(shell[start:],'if (key == KEY_TAB)')
route=r'''
enum class Screen{Home,Terminal,Commands,Settings,Files};Screen screen;unsigned transitions=0;void go(Screen target){screen=target;++transitions;}
void tabKey(KeyCode key){TAB_HANDLER}
int main(){
 for(auto target:{Screen::Home,Screen::Commands,Screen::Settings,Screen::Files}){
  for(auto keys:{std::vector<uint8_t>{1,3,19},std::vector<uint8_t>{3,1,19,4},std::vector<uint8_t>{19,4,1,10}}){
   BPCInput::Engine engine;BPCInput::Event event;screen=target;transitions=0;
   for(auto sw:keys)if(engine.feedSwitch(sw,true,event)&&event.pressed())tabKey(event.key);
   assert(screen==target&&transitions==0);
   for(auto sw:keys)engine.feedSwitch(sw,false,event);assert(!engine.ctrl()&&!engine.shift());
  }
 }
 screen=Screen::Terminal;tabKey(KEY_TAB);assert(screen==Screen::Commands);
 puts("PASS production S3 Tab route with real 3/4-key matrix chords including A/Ctrl/Shift: no terminal transition or discarded releases");
}
'''.replace('TAB_HANDLER',tab)
with tempfile.TemporaryDirectory(prefix='stern-0813-') as d:
    env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
    for name,src,flags in [('lid',prelude+state+block(hardware,'bool initOLED()')+block(hardware,'void servicePanelSleep()')+block(hardware,'bool presentOLED(')+block(hardware,'void pollLidOLED()')+checks,[]),('lid_gba',prelude+state+block(hardware,'bool initOLED()')+block(hardware,'void servicePanelSleep()')+block(hardware,'bool presentOLED(')+block(hardware,'void pollLidOLED()')+checks,['-DSTERN_GBA_MEMORY']),('routing',prelude+route,[])]:
        p=Path(d)/(name+'.cpp');p.write_text(src);exe=Path(d)/name
        subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'include'),*flags,str(p),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],env=env,check=True)
assert '{"Terminal", "terminal"}' in (r/'src/menu.cpp').read_text()
