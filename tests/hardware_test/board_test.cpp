#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <esp_timer.h>
#include "s3_board.h"
#include "haptic_envelope.h"
#include "system_settings.h"
#include <array>
#include <vector>
#include <string>
#include <cassert>
#include <cstdlib>
SerialMock Serial;TwoWire Wire;
unsigned ccMV=0;uint32_t analogReadMilliVolts(int){return ccMV;}
namespace SystemSettings {bool haptics=true,limit=false;bool five=true;bool peripheral5VEnabled(){return five;}uint32_t rev=0;void begin(){}bool energy=false;bool energySaving(){return energy;}bool buttons=true;bool hapticsEnabled(){return haptics&&!energy&&five;}bool buttonHapticsEnabled(){return buttons&&hapticsEnabled();}uint8_t ceiling=80;uint8_t level=2;uint8_t hapticLevel(){return level;}uint8_t chargeCeiling(){return limit?ceiling:0;}const Config& get(){static Config config;config.haptics=haptics;config.buttonHaptics=buttons;config.energySaving=energy;config.hapticLevel=level;return config;}bool chargeLimit80(){return limit;}uint32_t revision(){return rev;}}
namespace StatusLED{void begin(){}void poll(){}}
std::array<uint8_t,256> regs;
std::vector<std::pair<int,int>> pins;
std::vector<uint8_t> bytes;
int step=0;uint8_t op=0,reg=0;bool active=false,connected=true,ack=true,stuck=false;
unsigned motorRises=0,motorFalls=0;bool lidHigh=true;
unsigned bits=0;uint8_t value=0;uint32_t ticks=0;
void digitalWrite(int pin,int level){if(pin==16)lidHigh=level==HIGH;if(pin==4&&level==LOW)step=0;pins.emplace_back(pin,level);}
void pinMode(int pin,int mode){assert(pin!=16||mode==OUTPUT);}
int digitalRead(int pin){assert(pin==16||pin==8||pin==9);return pin==16?(lidHigh?HIGH:LOW):HIGH;}
void delay(unsigned n){ticks+=n*1000;dispatchTimer();}void delayMicroseconds(unsigned n){ticks+=n;dispatchTimer();}uint32_t micros(){return ticks+=10;}uint32_t millis(){return ticks/1000;}
void SPIClass::begin(int sck,int miso,int mosi,int cs){assert(sck==12&&miso==13&&mosi==11&&cs==4);}
void TwoWire::begin(int sda,int scl,int speed){assert(sda==8&&scl==9&&speed==100000);}
uint8_t SPIClass::transfer(uint8_t v){
 if(step++==0){op=v;return 0;}
 if(step==2){reg=v;return 0;}
 if(op==0x41){
  if(!connected)return 255;
  if(reg==0x12){uint8_t gpio=regs[0x14]|regs[0x00];if(active&&bits==9&&ack)gpio&=~0x80;if(stuck)gpio&=~0x40;return gpio;}
  return regs[reg];
 }
 assert(op==0x40);
 if(reg==0){
  bool oldScl=regs[0]&0x40,oldSda=regs[0]&0x80,newScl=v&0x40,newSda=v&0x80;
  if(oldScl&&newScl&&oldSda&&!newSda){active=true;bits=0;value=0;}
  if(oldScl&&newScl&&!oldSda&&newSda){active=false;bits=0;}
  if(active&&!oldScl&&newScl){++bits;if(bits<=8)value=(value<<1)|newSda;}
  if(active&&oldScl&&!newScl&&bits==9){bytes.push_back(value);bits=0;value=0;}
 }
 if(reg==0x15){if(!(regs[reg]&0x20)&&(v&0x20))++motorRises;if((regs[reg]&0x20)&&!(v&0x20))++motorFalls;}
 regs[reg]=v;return 0;
}
int main(int argc,char** argv){
#ifdef STERN_TEST_GBA_HALF_STEP
 constexpr int encoderStepsPerCycle=2;
#else
 constexpr int encoderStepsPerCycle=2;
#endif
 auto takeCycle=[&](int sign){for(int n=0;n<encoderStepsPerCycle;++n)assert(S3Board::encoderPending()&&S3Board::takeEncoderStep()==sign);assert(!S3Board::encoderPending());};
 regs.fill(0);regs[0]=regs[1]=255;Wire.ip[0x24]=0xd6;
 if(argc>1&&std::string(argv[1])=="missing")connected=false;
 const bool missingTimer=argc>1&&std::string(argv[1])=="timer-missing";
 timerCreateFails=missingTimer;
 assert(S3Board::begin()==connected);
 assert(!pins.empty()&&pins[0]==std::make_pair(17,LOW));
 bool rail=false,charge=false;
 for(auto p:pins){if(p.first==5&&p.second==HIGH)rail=true;if(p.first==6&&p.second==HIGH)charge=true;}
 assert(rail&&charge);
 if(!connected){assert(!S3Board::ready());assert(!S3Board::oledProbe(0x3c));puts("PASS: missing MCP fails safely");return 0;}
 if(missingTimer){
  S3Board::menuHaptic();assert(!(regs[0x15]&0x20));
  timerCreateFails=false;S3Board::menuHaptic();assert(regs[0x15]&0x20);delay(100);assert(!(regs[0x15]&0x20));
  puts("PASS haptic timer allocation failure recovers on the next request without sleep/reboot");return 0;
 }
 assert(regs[0x14]==0x20&&regs[0x15]==0&&regs[0]==0xcf&&regs[1]==0xcf);
 S3Board::resetTFT();assert(regs[0x14]==0x20);
 for(int state : {1,3,2,0}){regs[0x13]=uint8_t(state<<6);delay(5);S3Board::poll();}
 takeCycle(-1);
 for(int state : {2,3,1,0}){regs[0x13]=uint8_t(state<<6);delay(5);S3Board::poll();}
 takeCycle(1);
 regs[0x13]=0xc0;delay(5);S3Board::poll();assert(!S3Board::encoderPending());
 bytes.clear();const uint8_t data[]={0xae,0xd5,0x80};assert(S3Board::oledWrite(0x3c,0,data,3));
 assert(bytes==std::vector<uint8_t>({0x78,0,0xae,0xd5,0x80}));
 assert(regs[0x14]==0x20&&regs[0]==0xcf);                                                
 ack=false;assert(!S3Board::oledProbe(0x3c));ack=true;
 stuck=true;uint32_t before=micros();assert(!S3Board::oledProbe(0x3c));assert(micros()-before<5000);
 assert(Wire.ip[0]==0x37);assert(S3Board::setBoostAwake(false)&&Wire.ip[0]==0x15);
 assert(S3Board::setBoostAwake(true)&&Wire.ip[0]==0x37);for(auto reg:Wire.writes)assert(reg==0||reg==0x23||reg==0x24);assert(Wire.ip[0x24]==0xce);
                                                                             
 stuck=false;for(int strength=1;strength<=5;++strength){SystemSettings::level=strength;delay(160);S3Board::menuHaptic();assert(regs[0x15]&0x20);
  unsigned high=0;for(unsigned ms=0;ms<Haptic::Envelope::duration(strength)/1000;++ms){if(regs[0x15]&0x20)++high;S3Board::menuHaptic();delay(1);}
  assert(high==Haptic::Envelope::duration(strength)/1000);assert(!(regs[0x15]&0x20)&&!testTimer.active);S3Board::menuHaptic();assert(!(regs[0x15]&0x20));
 }
                                                                              
                                                                              
 regs[1]|=0x20;delay(160);S3Board::menuHaptic();assert(!(regs[1]&0x20)&&(regs[0x15]&0x20));delay(100);
 regs[0]=0x8f;regs[1]|=0x10;
 assert(S3Board::diagnosticAmp(true)&&!(regs[1]&0x10)&&(regs[0x15]&0x10)&&regs[0]==0x8f);
 assert(S3Board::diagnosticAmp(false)&&!(regs[0x15]&0x10));regs[0]=0xcf;
 puts("PASS cold-start load recovery: motor/amp direction and latch readbacks, independent OLED direction, bounded retries and unrelated-bit preservation");
 delay(160);S3Board::menuHaptic();delay(1000);assert(!(regs[0x15]&0x20)&&!testTimer.active);                                                               
 delay(160);S3Board::menuHaptic();S3Board::cancelMenuHaptic();assert(!(regs[0x15]&0x20));
 delay(160);S3Board::menuHaptic();assert(S3Board::diagnosticVibration(true));delay(50);assert(regs[0x15]&0x20);
 S3Board::menuHaptic();delay(50);assert(regs[0x15]&0x20);                                  
 delay(50);assert(!(regs[0x15]&0x20)&&!testTimer.active);                              
 S3Board::menuHaptic();assert(regs[0x15]&0x20);delay(100);
 assert(S3Board::diagnosticVibration(false));assert(regs[0x15]==0&&regs[0x14]==0x20);
                                                                             
 assert(S3Board::diagnosticVibration(true));timerPaused=true;delay(1200000);
 S3Board::menuHaptic();assert(regs[0x15]&0x20);timerPaused=false;delay(100);assert(!(regs[0x15]&0x20));
                                                                                 
 delay(160);S3Board::menuHaptic();assert(regs[0x15]&0x20);timerPaused=true;delay(1200000);
 auto rises=motorRises,falls=motorFalls;S3Board::menuHaptic();assert(regs[0x15]&0x20&&motorRises==rises+1&&motorFalls==falls+1);timerPaused=false;delay(100);assert(!(regs[0x15]&0x20));
                                                                          
 delay(160);timerStartFails=true;S3Board::menuHaptic();assert(!(regs[0x15]&0x20));timerStartFails=false;delay(160);S3Board::menuHaptic();assert(regs[0x15]&0x20);S3Board::cancelMenuHaptic();assert(!testTimer.active&&!(regs[0x15]&0x20));
 timerStartFails=true;assert(!S3Board::diagnosticVibration(true)&&!(regs[0x15]&0x20));timerStartFails=false;
                                                                        
                                                                                 
 Wire.shortIP=true;const auto noIPReads=Wire.requests;
 for(unsigned click=0;click<1200;++click){
  delay(160);S3Board::menuHaptic();assert(regs[0x15]&0x20);delay(90);assert(!(regs[0x15]&0x20));
  S3Board::buttonHaptic();
 }
 assert(Wire.requests==noIPReads);                                             
 assert(S3Board::diagnosticAmp(true)&&(regs[0x15]&0x10));
 assert(S3Board::diagnosticAmp(false));
                                                                             
 Wire.shortIP=false;Wire.toggleSYS0OnReadback=0x20;Wire.sys0Reads=0;
 assert(!S3Board::setBoostAwake(true));
 Wire.toggleSYS0OnReadback=0;assert(S3Board::setBoostAwake(true));
 delay(160);S3Board::menuHaptic();assert(regs[0x15]&0x20);delay(100);
 puts("PASS1200 encoder/button pulses with permanently short PMIC reads: no Wire from feedback, independent cutoff, amplifier stays usable; STOP protocol and genuine boost mismatch reporting");
 assert(!S3Board::hapticCommand(nullptr)&&!S3Board::hapticCommand("haptic test extra"));
 assert(S3Board::hapticCommand("haptic status"));assert(S3Board::hapticCommand("haptic reset"));
 assert(S3Board::hapticCommand("haptic test")&&(regs[0x15]&0x20));delay(100);
 for(unsigned level=1;level<=5;++level){SystemSettings::level=level;delay(160);S3Board::buttonHaptic();assert(regs[0x15]&0x20);delay(100);assert(!(regs[0x15]&0x20));}
 SystemSettings::buttons=false;delay(160);S3Board::buttonHaptic();assert(!(regs[0x15]&0x20));S3Board::menuHaptic();assert(regs[0x15]&0x20);delay(100);SystemSettings::buttons=true;
                                                                                        
 regs[0x13]=0xcf;S3Board::pollEncoder();delay(13);S3Board::pollEncoder();delay(160);
 regs[0x13]=0xce;S3Board::pollEncoder();delay(13);S3Board::pollEncoder();assert(regs[0x15]&0x20);delay(160);S3Board::pollEncoder();assert(!(regs[0x15]&0x20));
                                                                             
                                                                      
 auto side=[&](uint8_t pins){regs[0x13]=pins;delayMicroseconds(600);S3Board::pollEncoder();delay(13);S3Board::pollEncoder();};
 side(0xcf);side(0xc7);assert(!S3Board::screenOffByButton());side(0xcf);S3Board::armScreenButton();
 side(0xcf);assert(!S3Board::screenOffByButton()&&S3Board::displaySupplyEnabled());
 regs[0x13]=0xc7;S3Board::pollEncoder();delay(3);regs[0x13]=0xcf;S3Board::pollEncoder();delay(13);S3Board::pollEncoder();assert(!S3Board::screenOffByButton());
 side(0xc7);assert(S3Board::screenOffByButton()&&!S3Board::displaySupplyEnabled()&&S3Board::physicalDisplaySupplyEnabled());
 uint8_t filtered=0;assert(S3Board::readFPC(filtered)&&(filtered&8));S3Board::MCPState raw;assert(S3Board::inspectMCP(raw)&&!(raw.pinsB&8));
 delay(3000);S3Board::poll();assert(S3Board::screenOffByButton());
 side(0xcf);assert(S3Board::screenOffByButton());side(0xc7);assert(!S3Board::screenOffByButton()&&S3Board::displaySupplyEnabled());
                                                                          
 S3Board::applyDisplayPower(false);assert(!lidHigh&&!S3Board::physicalDisplaySupplyEnabled());
 assert(S3Board::oledProbe(0x3c)&&S3Board::oledWrite(0x3c,0,data,3));
 S3Board::setScreenEnabled(false);S3Board::applyDisplayPower(true);S3Board::setScreenEnabled(true);
 assert(lidHigh&&S3Board::displaySupplyEnabled());
 SystemSettings::five=false;++SystemSettings::rev;S3Board::poll();
 assert(!(Wire.ip[0]&0x22)&&!(regs[0x15]&0x30)&&!(regs[0x14]&0x10));
 assert(!S3Board::setBoostAwake(true)&&!S3Board::diagnosticAmp(true)&&!S3Board::diagnosticUSBHost(true));
 delay(3000);S3Board::poll();assert(!(Wire.ip[0]&0x22));
 SystemSettings::five=true;++SystemSettings::rev;S3Board::poll();assert((Wire.ip[0]&0x22)==0x22);
 puts("PASS removed-U21 board: GPIO16 output, independent OLED, reserved/debounced FPC4, explicit5V OFF survives service/retry and denies amplifier/host/boost");
                                                                       
 for(int cycle=0;cycle<20;++cycle){for(int state : {2,0,1,3}){regs[0x13]=uint8_t(state<<6);delayMicroseconds(600);S3Board::pollEncoder();}takeCycle(-1);}
 for(int cycle=0;cycle<20;++cycle){for(int state : {1,0,2,3}){regs[0x13]=uint8_t(state<<6);delayMicroseconds(600);S3Board::pollEncoder();}takeCycle(1);}
 assert(!S3Board::encoderPending());
                                                                                     
 assert(S3Board::encoderStatus().background);
 S3Board::encoderCapture(true);S3Board::encoderTrialMode(4);
 const auto beforeCal=S3Board::encoderStatus();
 for(int state:{1,0,2,3}){regs[0x13]=uint8_t(state<<6);delayMicroseconds(600);}
 const auto afterCal=S3Board::encoderStatus();
 assert(afterCal.stepsPlus-beforeCal.stepsPlus==1);
 assert(afterCal.rawPlus-beforeCal.rawPlus==4);
 assert(afterCal.edgesA-beforeCal.edgesA==2&&afterCal.edgesB-beforeCal.edgesB==2);
 assert(!S3Board::encoderPending());
 assert(S3Board::saveEncoderMode(4)&&S3Board::encoderMode()==4);
 S3Board::encoderCapture(false);
 for(int state:{2,0,1,3}){regs[0x13]=uint8_t(state<<6);delayMicroseconds(600);}
 assert(S3Board::takeEncoderStep()==-1&&!S3Board::encoderPending());
 assert(S3Board::saveEncoderMode(2));
 puts("PASS background timer without UI polls, calibration capture, trial mode, NVS save, shared mode and queued direction");
 auto sample=[&](){delay(2100);for(int n=0;n<8;++n){S3Board::poll();delay(11);}};
 Wire.gaugeOn=true;Wire.gauge[2]=0xd2;Wire.gauge[3]=0;Wire.gauge[4]=80;Wire.gauge[0x16]=0xff;Wire.gauge[0x17]=0xce;
 SystemSettings::limit=true;++SystemSettings::rev;sample();assert(!(Wire.ip[0]&0x10));assert(S3Board::chargeControl().confirmed);assert(S3Board::power().rateValid&&S3Board::power().rateRaw==-50);
 Wire.gauge[4]=79;sample();assert(!(Wire.ip[0]&0x10));
 Wire.gauge[4]=75;sample();assert(!(Wire.ip[0]&0x10));
 ccMV=1000;sample();sample();assert(Wire.ip[0]&0x10);
 Wire.gauge[4]=80;sample();assert(!(Wire.ip[0]&0x10));
 Wire.gauge[4]=75;sample();assert(!(Wire.ip[0]&0x10));
 ccMV=0;sample();sample();ccMV=1000;sample();sample();assert(Wire.ip[0]&0x10);
 Wire.gaugeOn=false;sample();assert(!(Wire.ip[0]&0x10));
 SystemSettings::limit=false;++SystemSettings::rev;sample();assert(Wire.ip[0]&0x10);assert(Wire.ip[0x24]==0xce);
 SystemSettings::haptics=false;delay(150);S3Board::menuHaptic();assert(regs[0x15]==0);assert(!S3Board::diagnosticVibration(true));
                                                                        
 SystemSettings::haptics=true;assert(S3Board::diagnosticAmp(true));assert(S3Board::diagnosticUSBHost(true));
 SystemSettings::energy=true;++SystemSettings::rev;S3Board::poll();assert(!(regs[0x14]&0x10)&&!(regs[0x15]&0x30)&&!(Wire.ip[0]&0x22));
 assert(!S3Board::diagnosticAmp(true)&&!S3Board::diagnosticUSBHost(true)&&!S3Board::diagnosticVibration(true)&&!S3Board::setBoostAwake(true));
 for(auto p:pins)assert(!(p.first==6&&p.second==LOW));
 SystemSettings::energy=false;++SystemSettings::rev;S3Board::poll();assert(!(regs[0x15]&0x30)&&!(regs[0x14]&0x10));
 Wire.ipOn=false;assert(S3Board::diagnosticAmp(true));S3Board::diagnosticAmp(false);assert(!S3Board::setBoostAwake(true));assert(pins.back()==std::make_pair(17,HIGH));delay(101);S3Board::poll();assert(std::find_if(pins.rbegin(),pins.rend(),[](const auto& p){return p.first==17;})->second==LOW);
 Wire.ipOn=true;delay(201);S3Board::poll();assert((Wire.ip[0]&0x22)==0x22&&!(regs[0x15]&0x10));assert(S3Board::diagnosticAmp(true));S3Board::diagnosticAmp(false);
 puts("PASS haptics: continuous pulses at all5 shared strengths,20min delayed normal/diagnostic callbacks, automatic150ms diagnostic cutoff, timer failures, cancel, boost readback masks/faults, status/test/reset, lid gate, button OFF preserves encoder and debounced FPC edges");
 puts("PASS production power policy: energy mode denies amp/host/vibration/boost, cancels loads, preserves VIN, restores only explicit requests; bounded KEY wake releases after100ms and retries readback independently of load commands");
 puts("PASS: fast600us transitions, configured UI steps in each direction, netlist pins, power order, removed-Hall GPIO16 output, host/amp/vibration off, TFT reset, real soft-I2C bytes, NACK and clock timeout");
}
