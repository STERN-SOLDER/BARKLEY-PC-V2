#include "system_settings.h"
namespace SystemSettings {bool encoderReversed(){return false;}}
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <deque>
#include <cassert>
#include <cstring>
#include "keypad.h"
#include "s3_board.h"
std::deque<int> keyEvents,encoderEvents;TwoWire Wire;SerialMock Serial;
uint8_t keyRegs[48]={};bool failConfig=false;uint32_t clockMs=0;
uint32_t millis(){return clockMs;}void delay(unsigned ms){clockMs+=ms;}
void TwoWire::begin(int a,int b,int c){assert(a==8&&b==9&&c==100000);}
namespace S3Board{void buttonHaptic(){}void menuHaptic(){}void poll(){}int encoderPending(){return encoderEvents.size();}int takeEncoderStep(){if(encoderEvents.empty())return 0;int s=encoderEvents.front();encoderEvents.pop_front();return s;}}
uint8_t raw(unsigned sw,bool down){return (sw%4)*10+sw/4+1+(down?128:0);}
int main(){
 MockGPIO::enabled()=true;BackendPrefs::mode()=0;BackendPrefs::value()=false;
                                                                     
 assert(Keypad.begin()&&Keypad.gpioRecovery()&&Keypad.backendMode()==KeyboardBackend::Mode::GPIO);
 BackendPrefs::mode()=99;assert(Keypad.begin()&&Keypad.gpioRecovery());
 assert(Keypad.setBackend(KeyboardBackend::Mode::Automatic));assert(!Keypad.gpioRecovery()&&Keypad.detectingBackend()&&BackendPrefs::mode()==3);
                                                                              
                                                                               
 BPCInput::Event e;encoderEvents.push_back(1);assert(Keypad.readInput(e)&&e.source==BPCInput::Source::Encoder);assert(Keypad.detectingBackend());
 clockMs+=2499;Keypad.available();assert(!Keypad.gpioRecovery());clockMs+=1;Keypad.available();assert(Keypad.gpioRecovery()&&!Keypad.detectingBackend()&&Keypad.automaticDetection());assert(strstr(Keypad.backendStatus(),"not verified"));assert(BackendPrefs::mode()==3);
                                                                                
                                                                    
 MockGPIO::pressed()=1u<<21;assert(Keypad.setBackend(KeyboardBackend::Mode::Automatic));clockMs+=2500;Keypad.available();assert(Keypad.gpioRecovery());
 for(int i=0;i<3;++i){clockMs+=32;Keypad.available();}assert(!Keypad.readInput(e));MockGPIO::pressed()=0;
 for(int i=0;i<3;++i){clockMs+=32;Keypad.available();}assert(!Keypad.readInput(e));
 MockGPIO::pressed()=1u<<21;for(int i=0;i<3;++i){clockMs+=32;Keypad.available();}assert(Keypad.readInput(e)&&e.key==KEY_ENTER);MockGPIO::pressed()=0;
 for(int i=0;i<3;++i){clockMs+=32;Keypad.available();}Keypad.readInput(e);
                                                                     
 assert(Keypad.begin()&&Keypad.detectingBackend());clockMs+=2500;keyEvents.push_back(raw(7,true));assert(Keypad.available()>0&&!Keypad.gpioRecovery());assert(Keypad.readInput(e)&&e.kind==BPCInput::Kind::ModeChanged);assert(!Keypad.detectingBackend());
 clockMs+=100000;Keypad.available();assert(!Keypad.gpioRecovery()&&strstr(Keypad.backendStatus(),"verified by"));keyEvents.push_back(raw(7,false));Keypad.readInput(e);
                                                                             
 assert(Keypad.begin());clockMs+=2500;keyEvents.push_back(raw(11,true));Keypad.available();assert(!Keypad.readInput(e));assert(Keypad.gpioRecovery()&&Keypad.automaticDetection());
                                                                          
 failConfig=true;assert(Keypad.begin()&&Keypad.gpioRecovery());assert(strstr(Keypad.backendStatus(),"setup failed"));assert(BackendPrefs::mode()==3);failConfig=false;
                                                           
 assert(Keypad.setGPIORecovery(false)&&!Keypad.automaticDetection());clockMs+=100000;Keypad.available();assert(!Keypad.gpioRecovery()&&BackendPrefs::mode()==2);assert(Keypad.begin()&&!Keypad.gpioRecovery());
 assert(Keypad.setGPIORecovery(true)&&BackendPrefs::mode()==1);assert(Keypad.begin()&&Keypad.gpioRecovery());
 BackendPrefs::failWrite()=true;assert(!Keypad.setBackend(KeyboardBackend::Mode::Automatic));assert(BackendPrefs::mode()==1&&Keypad.gpioRecovery());BackendPrefs::failWrite()=false;
 assert(!Keypad.setBackend(KeyboardBackend::Mode(255))&&BackendPrefs::mode()==1);
                                                                            
 for(unsigned i=0;i<8;++i){assert(Keypad.setAutomaticDetection(true));Keypad.prepareHandoff();clockMs+=3000;Keypad.available();assert(!Keypad.ready());assert(Keypad.begin()&&Keypad.detectingBackend());assert(Keypad.prepareEnterWake());assert(Keypad.gpioRecovery()&&keyRegs[1]==2);assert(Keypad.begin()&&Keypad.automaticDetection());}
                                                              
 clockMs=0xfffffff0;assert(Keypad.begin());clockMs+=2500;Keypad.available();assert(Keypad.gpioRecovery());
 puts("PASS actual shared driver: GPIO upgrade/default; persisted manual GPIO/FIFO/AUTO; real matrix verification only; idle/invalid/deadline/setup-failure fallback; held-key protection; no re-probing verified FIFO; NVS failure; handoff/sleep isolation; millis rollover");
}
