#include "system_settings.h"
namespace SystemSettings{bool encoderReversed(){return false;}}
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <deque>
#include <cassert>
#include "keypad.h"
#include "s3_board.h"
unsigned hapticRequests=0;std::deque<int> keyEvents,encoderEvents;TwoWire Wire;SerialMock Serial;
uint8_t keyRegs[48]={};bool failConfig=false;uint32_t clockMs=0;
uint32_t millis(){return clockMs;}void delay(unsigned ms){clockMs+=ms;}
void TwoWire::begin(int a,int b,int c){assert(a==8&&b==9&&c==100000);}
namespace S3Board{void buttonHaptic(){}void menuHaptic(){++hapticRequests;}void poll(){}int encoderPending(){return !encoderEvents.empty();}int takeEncoderStep(){if(encoderEvents.empty())return 0;int s=encoderEvents.front();encoderEvents.pop_front();return s;}}
void settle(){for(int n=0;n<3;++n){clockMs+=32;Keypad.available();}}
void edge(unsigned sw,bool down){if(down)MockGPIO::pressed()|=1u<<sw;else MockGPIO::pressed()&=~(1u<<sw);settle();}
int main(){
 MockGPIO::enabled()=true;assert(Keypad.setGPIORecovery(true));assert(Keypad.gpioRecovery()&&BackendPrefs::mode()==1);BPCInput::Event e;
                                                                              
 MockGPIO::pressed()=1u<<21;assert(Keypad.begin());settle();assert(!Keypad.readInput(e));MockGPIO::pressed()=0;settle();assert(!Keypad.readInput(e));edge(21,true);assert(Keypad.readInput(e)&&e.key==KEY_ENTER);edge(21,false);assert(Keypad.readInput(e));
                                                                               
 for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;edge(sw,true);assert(Keypad.readInput(e)&&e.sw==sw);assert(!Keypad.readInput(e));edge(sw,false);assert(Keypad.readInput(e)&&e.sw==sw&&e.kind==BPCInput::Kind::Release);}
 assert(keyEvents.empty());
 for(int mode=0;mode<3;++mode){for(unsigned sw:{5u,6u,21u}){edge(sw,true);assert(Keypad.readInput(e)&&e.pressed());assert(sw==21?e.key==KEY_ENTER:BPCInput::listKey(e)==(sw==5?KEY_UP:KEY_DOWN));edge(sw,false);assert(Keypad.readInput(e));}edge(7,true);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::ModeChanged);edge(7,false);assert(Keypad.readInput(e));}
                                                                                 
 assert(Keypad.begin());Keypad.setInputContext(BPCInput::Context::Text);MockGPIO::pressed()=(1u<<19)|(1u<<8);settle();assert(Keypad.readInput(e)&&e.sw==19);assert(Keypad.readInput(e)&&e.text=='E');MockGPIO::pressed()=0;settle();assert(Keypad.readInput(e)&&e.sw==19);assert(Keypad.readInput(e)&&e.sw==8);
                                                                                   
 for(unsigned n=0;n<20;++n){edge(7,true);Keypad.readInput(e);MockGPIO::pressed()=0;Keypad.prepareHandoff();assert(!Keypad.ready());assert(Keypad.begin()&&Keypad.gpioRecovery());assert(Keypad.inputMode()==BPCInput::Mode::Default);edge(5,true);assert(Keypad.readInput(e)&&e.sw==5);edge(5,false);assert(Keypad.readInput(e));}
 assert(Keypad.prepareEnterWake());assert(keyRegs[1]==2&&keyRegs[0x24]==32&&keyRegs[0x1a]==2);clockMs+=1000;assert(Keypad.available()==0&&Keypad.ready());assert(Keypad.begin()&&Keypad.gpioRecovery());
 MockGPIO::fail()=true;clockMs+=32;Keypad.available();assert(!Keypad.ready()&&!Keypad.isSwitchPressed(5));MockGPIO::fail()=false;clockMs+=501;Keypad.available();assert(Keypad.ready());
 BackendPrefs::fail()=true;assert(!Keypad.setGPIORecovery(false)&&BackendPrefs::mode()==1);BackendPrefs::fail()=false;
 assert(Keypad.setGPIORecovery(false)&&!Keypad.gpioRecovery());assert(keyRegs[1]==1&&keyRegs[0x1d]==15&&keyRegs[0x1e]==63&&keyRegs[0x24]==0);
                                                                     
 for(int layer=0;layer<3;++layer){
  MockGPIO::pressed()=0;assert(Keypad.setGPIORecovery(true));
  for(int n=0;n<layer;++n){edge(7,true);Keypad.readInput(e);edge(7,false);Keypad.readInput(e);}
  S3Board::testScreenOff()=true;
  for(int n=0;n<3;++n){edge(15,true);assert(!Keypad.readInput(e));assert(S3Board::testScreenOff()==(n<2));edge(15,false);Keypad.readInput(e);}
 }
 puts("PASS real scanner wake: three SW15 presses restore TFT in DEFAULT/LETTERS/123; wake spaces consumed");
 puts("PASS actual KeypadManager GPIO:all23 paths without native FIFO, Fn/S/X/Enter all layers, Shift chord,20 app handoffs, persisted backend, Enter GPIO wake arm/poll isolation, I2C recovery and preference-save failure, return to original FIFO backend");
}
