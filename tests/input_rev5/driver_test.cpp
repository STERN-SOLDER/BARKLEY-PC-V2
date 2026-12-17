#include "system_settings.h"
namespace SystemSettings {bool reversed=false;bool encoderReversed(){return reversed;}}
#include <Arduino.h>
#include <Wire.h>
#include <deque>
#include <Preferences.h>
#include <cassert>
#include "keypad.h"
#include "s3_board.h"
unsigned buttonRequests=0;unsigned hapticRequests=0;std::deque<int> keyEvents,encoderEvents;TwoWire Wire;SerialMock Serial;
uint8_t keyRegs[48]={};bool failConfig=false;uint32_t clockMs=0;
uint32_t millis(){return clockMs;}void delay(unsigned ms){clockMs+=ms;}
void TwoWire::begin(int a,int b,int c){assert(a==8&&b==9&&c==100000);}
namespace S3Board{void buttonHaptic(){++buttonRequests;}void menuHaptic(){++hapticRequests;}void poll(){}int encoderPending(){return !encoderEvents.empty();}int takeEncoderStep(){if(encoderEvents.empty())return 0;int x=encoderEvents.front();encoderEvents.pop_front();return x;}}
uint8_t raw(unsigned sw,bool down){return (sw%4)*10+sw/4+1+(down?128:0);}
void event(unsigned sw,bool down){if((keyRegs[0x1d]&(1<<(sw%4)))&&(keyRegs[0x1e]&(1<<(sw/4))))keyEvents.push_back(raw(sw,down));}
int main(){
 BackendPrefs::mode()=2;
 assert(Keypad.begin());assert(TcaModel::noNativeParkOrOutput());assert(keyRegs[0x23]==0&&keyRegs[0x24]==0&&keyRegs[0x25]==0);assert(Keypad.inputMode()==BPCInput::Mode::Default);
 assert(Keypad.keyAt(0,0)==KEY_Q&&Keypad.keyAt(1,0)==KEY_A&&Keypad.keyAt(1,5)==KEY_ENTER&&Keypad.keyAt(2,5)==KEY_H);
 BPCInput::Event e;
                                                                  
 for(int m=0;m<3;++m){
  keyEvents.push_back(0x90);assert(Keypad.readInput(e)&&e.key==KEY_ENTER&&e.sw==21&&e.row==1&&e.col==5);
  keyEvents.push_back(0x10);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::Release&&e.key==KEY_ENTER);
  event(7,true);Keypad.readInput(e);event(7,false);Keypad.readInput(e);
 }

 for(unsigned sw=0;sw<24;++sw){if(sw==11||sw==7)continue;event(sw,true);assert(Keypad.readInput(e)&&e.sw==sw&&e.pressed());assert(Keypad.lastRawEvent()==raw(sw,true)&&Keypad.isSwitchPressed(sw));
  event(sw,false);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::Release);assert(!Keypad.isSwitchPressed(sw));}
 event(7,true);assert(Keypad.getKey()==KEY_NONE&&Keypad.inputMode()==BPCInput::Mode::Letters&&Keypad.isFnPressed());
 event(7,true);assert(Keypad.getKey()==KEY_NONE&&Keypad.inputMode()==BPCInput::Mode::Letters);
 event(7,false);Keypad.getKey();assert(!Keypad.isFnPressed());
 event(20,true);assert(Keypad.getKey()==KEY_P&&Keypad.getChar()=='p');event(20,false);Keypad.getKey();assert(!Keypad.getChar());
 event(7,true);Keypad.getKey();event(7,false);Keypad.getKey();assert(Keypad.inputMode()==BPCInput::Mode::Numbers);
 event(20,true);assert(Keypad.getKey()==KEY_CHAR&&Keypad.getChar()=='6');event(20,false);Keypad.getKey();
 event(7,true);Keypad.getKey();event(7,false);Keypad.getKey();assert(Keypad.inputMode()==BPCInput::Mode::Default);
 event(20,true);assert(Keypad.getKey()==KEY_BACK&&!Keypad.getChar());event(20,false);Keypad.getKey();
 event(3,true);Keypad.getKey();event(20,true);assert(Keypad.getKey()==KEY_Y&&Keypad.getChar()=='y');event(3,false);Keypad.getKey();event(20,false);Keypad.getKey();
                                                                               
 event(3,true);Keypad.getKey();event(3,false);encoderEvents.push_back(1);
 assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::Release&&!Keypad.isCtrlPressed());
 assert(Keypad.readInput(e)&&e.source==BPCInput::Source::Encoder&&e.key==KEY_DOWN);
 SystemSettings::reversed=true;encoderEvents.push_back(1);assert(Keypad.readInput(e)&&e.key==KEY_UP);SystemSettings::reversed=false;encoderEvents.push_back(1);assert(Keypad.readInput(e)&&e.key==KEY_DOWN);
 assert(Keypad.lastRawEvent()==0&&Keypad.lastRow()==255&&Keypad.lastEncoderStep()==1);
 Keypad.setInputContext(BPCInput::Context::Text);event(0,true);assert(Keypad.getKey()==KEY_Q&&Keypad.getChar()=='q');event(0,false);Keypad.getKey();
 encoderEvents.push_back(-1);assert(Keypad.readInput(e)&&e.key==KEY_LEFT&&!e.text);
 auto buttonBefore=buttonRequests;
 event(3,true);assert(Keypad.readInput(e)&&buttonRequests==buttonBefore+1);event(3,true);assert(!Keypad.readInput(e)&&buttonRequests==buttonBefore+1);event(3,false);assert(Keypad.readInput(e)&&buttonRequests==buttonBefore+1);
 event(7,true);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::ModeChanged&&buttonRequests==buttonBefore+2);event(7,false);assert(Keypad.readInput(e)&&buttonRequests==buttonBefore+2);
 assert(hapticRequests==4);event(11,true);assert(!Keypad.readInput(e));
 Keypad.flush();assert(!Keypad.isPressed(KEY_CTRL));
                                                                                         
 assert(Keypad.begin());event(21,true);Keypad.readInput(e);assert(!Keypad.prepareEnterWake());
 event(21,false);Keypad.readInput(e);assert(Keypad.prepareEnterWake());
 assert(keyRegs[0x1D]==0x0f&&keyRegs[0x1E]==0x3f&&keyRegs[0x1F]==0&&keyRegs[1]==1);
 for(unsigned sw:{5u,6u,7u}){event(sw,true);assert(Keypad.readInput(e));event(sw,false);Keypad.readInput(e);}
 assert(Keypad.begin()&&keyRegs[0x1D]==0x0f&&keyRegs[0x1E]==0x3f);
 for(unsigned sw:{5u,6u}){event(sw,true);assert(Keypad.readInput(e)&&BPCInput::listKey(e)==(sw==5?KEY_UP:KEY_DOWN));event(sw,false);assert(Keypad.readInput(e));}
 failConfig=true;assert(!Keypad.begin());encoderEvents.push_back(1);assert(Keypad.available()>0&&Keypad.readInput(e)&&e.source==BPCInput::Source::Encoder);
 failConfig=false;clockMs+=501;Keypad.available();assert(Keypad.ready()&&keyRegs[0x1d]==15&&keyRegs[0x1e]==63);
 for(unsigned mode=0;mode<3;++mode){for(unsigned sw:{5u,6u}){event(sw,true);assert(Keypad.readInput(e)&&BPCInput::listKey(e)==(sw==5?KEY_UP:KEY_DOWN));if(mode==2)assert(e.key==KEY_CHAR);event(sw,false);Keypad.readInput(e);}event(7,true);Keypad.readInput(e);event(7,false);Keypad.readInput(e);}
                                                                             
 for(unsigned cycle=0;cycle<40;++cycle){
  event(7,true);Keypad.readInput(e);event(19,true);Keypad.readInput(e);
  keyEvents.push_back(raw(5,true));                                   
  if(cycle%5!=4){Keypad.prepareHandoff();assert(!Keypad.ready());assert(keyEvents.empty());
   clockMs+=501;Keypad.available();assert(!Keypad.ready());                             
   assert(keyRegs[0x1d]==15&&keyRegs[0x1e]==63&&keyRegs[0x24]==0);}
                                                                               
                                                                                    
  const bool partial=cycle%3==0;
  if(partial)TcaModel::partialMux();else keyRegs[0x24]=63;
  TcaModel::state().writes.clear();
  assert(Keypad.begin()&&keyEvents.empty());assert(TcaModel::noNativeParkOrOutput());
  assert(keyRegs[0x23]==0&&keyRegs[0x24]==0&&keyRegs[0x25]==0);
  if(!partial)for(const auto& w:TcaModel::state().writes)assert(w.reg!=0x1d&&w.reg!=0x1e);                             
  assert(Keypad.inputMode()==BPCInput::Mode::Default&&!Keypad.isShiftPressed()&&!Keypad.isFnPressed());
                                                                            
  for(unsigned sw=0;sw<24;++sw){if(sw==7||sw==11)continue;event(sw,true);assert(Keypad.readInput(e)&&e.sw==sw&&e.pressed());event(sw,false);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::Release);}
                                                                             
  event(7,false);Keypad.readInput(e);event(19,false);Keypad.readInput(e);
  for(unsigned mode=0;mode<3;++mode){
   for(unsigned sw:{5u,6u,21u}){event(sw,true);assert(Keypad.readInput(e)&&e.pressed());assert(sw==21?e.key==KEY_ENTER:BPCInput::listKey(e)==(sw==5?KEY_UP:KEY_DOWN));event(sw,false);Keypad.readInput(e);}
   event(7,true);assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::ModeChanged);event(7,true);assert(!Keypad.readInput(e));event(7,false);Keypad.readInput(e);
   assert(unsigned(Keypad.inputMode())==(mode+1)%3);
  }
 }
                                                                               
 TcaModel::partialMux();TcaModel::state().failMatrix=true;assert(!Keypad.begin());
 TcaModel::state().failMatrix=false;assert(Keypad.begin());
                                                                              
 TcaModel::state().failPark=true;Keypad.prepareHandoff();assert(Keypad.begin());TcaModel::state().failPark=false;
                                                                      
 TcaModel::state().stuckFIFO=true;Keypad.flush();Keypad.prepareHandoff();assert(!Keypad.begin());
 TcaModel::state().stuckFIFO=false;clockMs+=501;Keypad.available();assert(Keypad.ready());
 puts("PASS actual native configuration history:40 restarts, full mux preserved, partial mux repaired, stale directions/FIFO/held modifiers, no GPIO parking or forced column outputs, lost-write rejection and bounded stuck FIFO recovery");
 puts("PASS actual KeypadManager + mock TCA/MCP: all23 edges, mode cycling, no duplicate Fn, P/6/Backspace/CtrlY, modifier-release priority, text/encoder, raw metadata, absent switch");
}
