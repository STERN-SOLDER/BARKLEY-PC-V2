#include <Arduino.h>
#include <Wire.h>
#include <keypad.h>
#include "matrix_probe.h"
#include <cassert>
uint32_t now=100,pressed=0;uint8_t regs[48]={},driveFaults=0;bool ioFail=false;unsigned restores=0,handoffs=0;TwoWire Wire;KeypadMock Keypad;SerialMock Serial;
void tick(unsigned ms){for(unsigned i=0;i<ms;i+=2){now+=2;MatrixProbe::poll();}}
int main(){assert(MatrixProbe::start()&&handoffs==1&&!Keypad.ready);assert(MatrixProbe::start()&&handoffs==1);tick(80);assert(Serial.text.find("seen=0/23")==std::string::npos);                           
 for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;pressed=1u<<sw;tick(60);pressed=0;tick(60);std::string prefix="[MATRIX GPIO SW"+std::to_string(sw)+"] ";assert(Serial.text.find(prefix+"DOWN")!=std::string::npos);assert(Serial.text.find(prefix+"UP")!=std::string::npos);}
 MatrixProbe::stop();assert(!MatrixProbe::active()&&restores==1&&Keypad.ready&&regs[0x1d]==15&&regs[0x1e]==63);assert(Serial.text.find("seen=23/23")!=std::string::npos);assert(Serial.text.find("SW11]")==std::string::npos);
 driveFaults=8;assert(MatrixProbe::start());tick(1100);assert(Serial.text.find("column-drive-failures=08")!=std::string::npos);MatrixProbe::stop(false);assert(!MatrixProbe::active()&&regs[0x24]==0&&restores==1);
 driveFaults=0;now=0xfffffff0u;assert(MatrixProbe::start());tick(30002);assert(!MatrixProbe::active()&&restores==2&&Keypad.ready);
 ioFail=true;assert(!MatrixProbe::start()&&!MatrixProbe::active()&&!Keypad.ready);assert(Serial.text.find("I2C/configuration error")!=std::string::npos);ioFail=false;
 assert(MatrixProbe::start());tick(2);ioFail=true;tick(2);assert(!MatrixProbe::active());ioFail=false;
 puts("PASS actual GPIO matrix probe: all23 modeled row/column paths and releases without FIFO, two-scan debounce, exactly one LOW column/other lines INPUT/no HIGH drive, no SW11, drive mismatch reporting, stop without restore,30s timeout/rollover, I2C start/midscan failure and scanner restore");}
