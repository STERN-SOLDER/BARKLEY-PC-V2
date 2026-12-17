namespace SystemUI {void invalidate(){}bool animationActive(){return false;}}
namespace SystemSettings {bool hapticsEnabled(){return true;}}
#include "sdk.h"
#include "s3_board.h"
#include "hardware_test.h"
#include "menu.h"
#include "sd_apps.h"
namespace SDApps {int count(){return 0;}const App* get(int){return nullptr;}}
uint32_t nowMs=10000,heldMask=0;bool hallHigh=true,mcpReady=true,powered=true,transferActive=false,amp=false,vibration=false,oledAck=true,failMemory=false;
unsigned ampOn=0,vibOn=0,ledWrites=0,gfxWrites=0,oledWrites=0,driverInstalls=0,driverUninstalls=0,btInitCount=0,btDeinitCount=0;
bool i2sFail=false;int wifiMode=0,wifiResults=-1,btStatus=0,blueStatus=0,bleInitError=0;std::string output;std::vector<void*> allocations;
SerialMock Serial;EspMock ESP;TwoWire Wire;Gfx tft,display;SDMock SD;KeypadMock Keypad;WiFiMock WiFi;
bool sdCardOK=false,oledOK=true;uint8_t oledAddress=0x3c;
namespace S3Board{
 MCPState state;PowerStatus p;
 const PowerStatus& power(){return p;}const char* batteryStateText(){return "Battery voltage detected";}const char* chargeStateText(){return "Not charging";}
 bool inspectMCP(MCPState& out){out=state;return mcpReady;}bool oledProbe(uint8_t){return oledAck;}
 void pollEncoder(){}
}
namespace BoardDiagnostics{
 bool active=false;std::string last;bool command(const char* s){last=s;active=strcmp(s,"diag stop")!=0;return true;}bool activeTest(){return active;}
}
void tick(unsigned dt=35,bool paint=true){nowMs+=dt;HardwareTest::poll(paint);}
void key(KeyCode k){BPCInput::Event e;e.kind=BPCInput::Kind::Press;e.key=k;HardwareTest::input(e);}
void enter(){BPCInput::Engine engine;BPCInput::Event e;assert(engine.feedFIFO(0x90,e));HardwareTest::input(e);assert(engine.feedFIFO(0x10,e));HardwareTest::input(e);}
void start(int page){HardwareTest::close();HardwareTest::begin(0xfe60,0x9300);for(int i=0;i<page;++i)key(KEY_DOWN);enter();tick();}
#include "../wheel/mock_runtime.h"
int main(){WheelMenu::observe=[](const WheelRaster::Model& m){++gfxWrites;for(int i=0;i<m.slots;++i){output+=m.labels[i];if(m.offsets[i]==0)highlight=m.labels[i];}++paletteDraws;};
 CommandMenu::begin(nowMs);bool files=false,terminal=false,preference=false;
 for(int i=0;i<CommandMenu::count();++i){const std::string command=CommandMenu::selection();
  assert(command!="help"&&command!="clear"&&command!="status"&&command!="info");
  files|=command=="ls";terminal|=command=="terminal";preference|=command=="gui";CommandMenu::handleKey(KEY_X,nowMs);
 }
 assert(files&&terminal&&preference);
 S3Board::state.pinsB=0xcf;S3Board::state.pinsA=0xef;
 HardwareTest::begin(0xfe60,0x9300);tick();assert(HardwareTest::active());
                                                                                     
 key(KEY_DOWN);key(KEY_ENTER);assert(BoardDiagnostics::last=="diag audio");key(KEY_ESC);assert(!BoardDiagnostics::active);
 start(2);S3Board::state.pinsB&=~1;tick(10);tick(40);assert(output.find("BUTTON 1")!=std::string::npos&&oledWrites>0);
 S3Board::state.pinsB|=1;tick(40);tick(40);assert(output.find("RELEASED")!=std::string::npos);
 for(int n=1;n<4;++n){start(2);S3Board::state.pinsB&=~(1<<n);tick(10);tick(40);assert(output.find("BUTTON "+std::to_string(n+1))!=std::string::npos);S3Board::state.pinsB|=1<<n;tick(40);tick(40);}
 start(3);for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;HardwareTest::matrix(0x80,sw%4,sw/4);tick();HardwareTest::matrix(0,sw%4,sw/4);}
 assert(output.find("seen 23 of 23")!=std::string::npos);key(KEY_ESC);assert(HardwareTest::active());
 HardwareTest::matrix(0x80,1,5);heldMask=1u<<21;tick(1001);heldMask=0;key(KEY_ESC);assert(!HardwareTest::active());
 start(5);assert(BoardDiagnostics::last=="diag led");HardwareTest::close();assert(!BoardDiagnostics::active);
 start(6);assert(sdCardOK&&output.find("Sector 0 read: PASS")!=std::string::npos);
 start(8);unsigned before=gfxWrites;powered=false;hallHigh=false;tick(10,false);tick(40,false);assert(gfxWrites==before);
 hallHigh=true;powered=true;tick(10);tick(40);HardwareTest::invalidate();tick();assert(output.find("Both states observed: YES")!=std::string::npos);
 start(10);assert(allocations.size()==2);HardwareTest::close();assert(allocations.empty());
 start(10);for(int i=0;i<900;++i)tick(2);assert(allocations.empty()&&output.find("RAM PASS / PSRAM PASS")!=std::string::npos);
 failMemory=true;start(10);tick();tick();assert(output.find("RAM SKIP / PSRAM SKIP")!=std::string::npos);failMemory=false;
 oledOK=false;oledAck=false;start(0);assert(output.find("OLED missing")!=std::string::npos);
 oledAck=true;key(KEY_ENTER);tick();assert(oledOK);
 HardwareTest::close();assert(allocations.empty());
                                                                                         
 TFT_eSprite buffer(&tft);buffer.setColorDepth(4);buffer.createSprite(318,150);
 CommandMenu::begin(nowMs);BPCInput::Engine engine;BPCInput::Event e;
 assert(engine.feedFIFO(0x90,e));assert(CommandMenu::handleKey(e.key,nowMs)==CommandMenu::Result::Execute);
 assert(engine.feedFIFO(0x10,e));
 for(int n=0;n<CommandMenu::count();++n){
  assert(CommandMenu::selectedIndex()==n);CommandMenu::draw(tft,&buffer,0xfe60,0x9300);
  assert(highlight==CommandMenu::label());assert(std::string(CommandMenu::selection())!="diag");
  CommandMenu::handleKey(KEY_X,nowMs);CommandMenu::tick(nowMs+=500,false,false);
 }
 assert(CommandMenu::selectedIndex()==0);
                                                                                            
 const char* names[]={"OLED / I2C animation","Sound / speaker","Buttons 1-4 / FPC","Keyboard / 23 keys","Encoder / movement","LED / rainbow","microSD / read-only","Battery / charging","Hall / magnet","Vibration motor","RAM / PSRAM samples","System overview","Display / colors"};
 for(int n=0;n<13;++n){
  HardwareTest::close();HardwareTest::begin(0xfe60,0x9300);
  for(int i=0;i<n;++i)key(KEY_DOWN);tick();if(highlight!=names[n])fprintf(stderr,"root %d expected [%s] got [%s]\n",n,names[n],highlight.c_str());assert(highlight==names[n]);
  output.clear();enter();tick();assert(output.find(names[n])!=std::string::npos);
 }
 HardwareTest::close();HardwareTest::begin(0xfe60,0x9300);
 for(int n=12;n>=0;--n){key(KEY_UP);tick();if(highlight!=names[n])fprintf(stderr,"root %d expected [%s] got [%s]\n",n,names[n],highlight.c_str());assert(highlight==names[n]);}
 for(auto theme:{0xfe60,0x7e0,0xf81f,0xf800,0xffff}){
  HardwareTest::close();HardwareTest::begin(theme,0x9300);tick();assert(highlight==names[0]);enter();tick();assert(paletteDraws>0);
 }
                                                              
 HardwareTest::close();spriteFail=true;HardwareTest::begin(0xfe60,0x9300);tick();enter();tick();HardwareTest::close();spriteFail=false;
 assert(allocations.empty());
 puts("PASS actual HardwareTest lifecycle: one-step menu, audio/LED cancel, FPC TFT+OLED, all23 raw keys + hold-enter exit, read-only SD, Hall without powered display, RAM pass/skip/cancel, OLED reprobe");
}
