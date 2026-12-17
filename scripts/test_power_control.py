"""Run the real cooperative TFT service in a host hardware model, plus input/rate edge cases."""
from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
source=(r/'src/hardware.cpp').read_text()
start=source.index('void servicePanelSleep(){');i=source.index('{',start);depth=1;j=i+1
while depth:
 if source[j]=='{':depth+=1
 elif source[j]=='}':depth-=1
 j+=1
service=source[start:j]
prefix=r'''#include <cstdint>
#include <cassert>
#include <vector>
#include <cstdio>
#define INPUT 0
#define OUTPUT 1
#define HIGH 1
#define LOW 0
#define TFT_BLACK 0
uint32_t now=0;bool tftEverReady=true,tftReady=true;uint8_t panelPhase=0;uint32_t panelAt=0;
uint32_t millis(){return now;}
unsigned pinModes[50]={};void pinMode(int pin,int mode){pinModes[pin]=mode;}void digitalWrite(int,int){}
namespace S3Board {bool off=false,power=true,reset=true;bool screenOffByButton(){return off;}bool physicalDisplaySupplyEnabled(){return power;}void applyDisplayPower(bool p){power=p;}void setTFTReset(bool p){reset=p;}}
namespace SystemUI{unsigned redraws=0;void invalidate(){++redraws;}}
struct TFT{std::vector<uint8_t> commands;void cancelOverlay(){}void writecommand(uint8_t c){assert(S3Board::power);commands.push_back(c);}void writedata(uint8_t){assert(S3Board::power);}void setRotation(int r){assert(r==3);}void resetViewport(){}void fillScreen(int){assert(S3Board::power);}}tft;
'''
suffix=r'''
int main(){
 S3Board::off=true;servicePanelSleep();assert(!S3Board::power&&!S3Board::reset&&!tftReady&&pinModes[38]==INPUT&&pinModes[18]==INPUT);
 for(int n=0;n<2000;++n){++now;servicePanelSleep();}assert(tft.commands.empty());
 S3Board::off=false;servicePanelSleep();assert(S3Board::power&&!tftReady&&!S3Board::reset);
 now+=19;servicePanelSleep();assert(!S3Board::reset);++now;servicePanelSleep();assert(S3Board::reset&&!tftReady);
 // Cancel an in-progress restoration. No stale phase can turn the TFT back on.
 S3Board::off=true;servicePanelSleep();assert(!S3Board::power&&!tftReady&&panelPhase==0);
 S3Board::off=false;unsigned audioPumps=0;
 for(int n=0;n<500;++n){++now;++audioPumps;servicePanelSleep();}
 assert(tftReady&&S3Board::power&&panelPhase==0&&audioPumps==500&&SystemUI::redraws==1);
 assert(!tft.commands.empty()&&tft.commands.front()==0x11&&tft.commands.back()==0x29);
 const auto count=tft.commands.size();for(int n=0;n<500;++n){++now;servicePanelSleep();}assert(tft.commands.size()==count);
 S3Board::off=true;servicePanelSleep();assert(!S3Board::power&&!tftReady);
 puts("PASS actual TFT service: power/reset/CS/DC ordering, no off-rail commands, cooperative timing, cancel during wake, no repeat initialization; audio loop remains schedulable");
}
'''
with tempfile.TemporaryDirectory(prefix='stern-power-') as d:
 p=Path(d);generated=p/'service.cpp';generated.write_text(prefix+service+suffix)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 for name,src in [('models',r/'tests/power_control/model_test.cpp'),('service',generated)]:
  binary=p/name
  subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(r/'include'),str(src),'-o',str(binary)],check=True)
  subprocess.run([str(binary)],check=True,env=env)
