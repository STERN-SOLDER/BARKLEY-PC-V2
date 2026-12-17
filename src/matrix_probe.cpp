#include "matrix_probe.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include <Arduino.h>
#include <Wire.h>
#include "keypad.h"
namespace MatrixProbe {
namespace {
bool running=false,haveCandidate=false;uint8_t address=0x34,column=0,phase=0,driveFaults=0,baseline=15;
uint32_t began=0,stepAt=0,lastReport=0,sweep=0,candidate=0,stable=0,seen=0,sweeps=0;
constexpr uint32_t POPULATED=0xffffffu&~(1u<<11);
bool wr(uint8_t r,uint8_t v){Wire.beginTransmission(address);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;}
bool rd(uint8_t r,uint8_t& v){Wire.beginTransmission(address);Wire.write(r);if(Wire.endTransmission(false)||Wire.requestFrom(address,uint8_t(1))!=1)return false;v=Wire.read();return true;}
bool expect(uint8_t r,uint8_t value){uint8_t v=0;return rd(r,v)&&v==value;}
void failed(const char* stage){Serial.printf("[MATRIX GPIO] I2C/configuration error during %s; restoring normal scanner.\r\n",stage);stop();}
void report(){Serial.printf("[MATRIX GPIO] scans=%lu seen=%u/23 pressed=%06lX baseline-rows=%02X column-drive-failures=%02X\r\n",(unsigned long)sweeps,__builtin_popcount(seen&POPULATED),(unsigned long)stable,baseline,driveFaults);}
}
bool active(){return running;}
bool start(){
 if(running)return true;
 address=Keypad.address()?Keypad.address():0x34;
                                                                                     
 Keypad.prepareHandoff();running=true;began=stepAt=lastReport=millis();
 phase=column=driveFaults=0;baseline=15;sweep=candidate=stable=seen=sweeps=0;haveCandidate=false;
                                                                                 
 if(!wr(1,0)||!wr(3,0)||!wr(0x23,0)||!wr(0x24,0)||!wr(0x25,0)||!wr(0x1d,0)||!wr(0x1e,0)||!wr(0x1f,0)){failed("GPIO release");return false;}
 for(uint8_t r=0x17;r<=0x19;++r)if(!wr(r,0)){failed("LOW latches");return false;}
 for(uint8_t r=0x1a;r<=0x1c;++r)if(!wr(r,0)){failed("GPI interrupts off");return false;}
 for(uint8_t r=0x20;r<=0x22;++r)if(!wr(r,0)){failed("GPI FIFO off");return false;}
 for(uint8_t r=0x29;r<=0x2b;++r)if(!wr(r,0xff)){failed("live GPIO reads");return false;}
 for(uint8_t r=0x2c;r<=0x2e;++r)if(!wr(r,0)){failed("input pull-ups");return false;}
 for(uint8_t r:{uint8_t(1),uint8_t(0x1d),uint8_t(0x1e),uint8_t(0x1f),uint8_t(0x23),uint8_t(0x24),uint8_t(0x25),uint8_t(0x17),uint8_t(0x18),uint8_t(0x19),uint8_t(0x2c),uint8_t(0x2d),uint8_t(0x2e)})if(!expect(r,0)){failed("GPIO readback");return false;}
 uint8_t discard=0;if(!rd(0x14,discard)||!rd(0x14,baseline)){failed("released row sample");return false;}baseline&=15;
 Serial.println("[MATRIX GPIO] TEST START:30 seconds. Press/release ONE key at a time, including ENTER,S,X,FN. No FIFO/scanner used; menu input paused. keypad stop ends test early.");
 if(baseline!=15)Serial.printf("[MATRIX GPIO] Rows already LOW with all columns released: %02X; not a normal released matrix.\r\n",baseline);
 return true;
}
void stop(bool restore){
 if(!running)return;running=false;
                                                                              
 bool released=wr(0x24,0);report();Serial.printf("[MATRIX GPIO] TEST END; all column directions INPUT write=%s.\r\n",released?"ACK":"FAILED");
 if(restore){const bool ok=Keypad.begin();Serial.println(ok?"[MATRIX GPIO] Normal scanner setup restored; real key operation still needs a press test.":"[MATRIX GPIO] Normal scanner restore FAILED; input polling will retry.");}
}
void poll(){
 if(!running)return;uint32_t now=millis();if(uint32_t(now-began)>=30000){stop();return;}
 if(uint32_t(now-stepAt)<2)return;stepAt=now;
 if(phase==0){
                                                                           
  if(!wr(0x24,0)||!wr(0x24,uint8_t(1u<<column))){failed("column select");return;}
  phase=1;return;
 }
 uint8_t rows=0,cols=0,discard=0;
 if(!rd(0x14,discard)||!rd(0x14,rows)||!rd(0x15,discard)||!rd(0x15,cols)){failed("row/column sample");return;}
 if(cols&(1u<<column))driveFaults|=1u<<column;
 for(unsigned row=0;row<4;++row)if(!(rows&(1u<<row)))sweep|=1u<<(column*4+row);
 phase=0;if(++column==6){column=0;++sweeps;
                                                                                 
  if(haveCandidate&&candidate==sweep){uint32_t changed=stable^sweep;for(unsigned sw=0;sw<24;++sw)if(changed&(1u<<sw))Serial.printf("[MATRIX GPIO SW%u] %s%s\r\n",sw,sweep&(1u<<sw)?"DOWN":"UP",sw==11?" (SW11 is not populated: unexpected path)":"");stable=sweep;seen|=stable;}
  candidate=sweep;haveCandidate=true;sweep=0;
 }
 if(uint32_t(now-lastReport)>=1000){report();lastReport=now;}
}
}
#endif
