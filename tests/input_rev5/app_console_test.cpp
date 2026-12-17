#include "system_settings.h"
namespace SystemSettings {bool encoderReversed(){return false;}}
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <deque>
#include <cassert>
#include "keypad.h"
#include "s3_board.h"
#include "app_keyboard_console.h"
std::deque<int> keyEvents,encoderEvents;TwoWire Wire;SerialMock Serial;
uint8_t keyRegs[48]={};bool failConfig=false;uint32_t clockMs=0;
uint32_t millis(){return clockMs;}void delay(unsigned ms){clockMs+=ms;}
void TwoWire::begin(int a,int b,int c){assert(a==8&&b==9&&c==100000);}
namespace S3Board{void buttonHaptic(){}void menuHaptic(){}void poll(){}int encoderPending(){return 0;}int takeEncoderStep(){return 0;}}
namespace SystemUI{bool serialCommand(const char* s){return !strcmp(s,"pc ping");}}
unsigned legacy=0;void shortcut(char c){assert(c=='q'||c=='r');++legacy;}
void send(const char* text,void(*callback)(char)=nullptr){for(;*text;++text)Serial.input.push_back(*text);while(Serial.available())AppKeyboardConsole::poll(callback);}
int main(){MockGPIO::enabled()=true;assert(Keypad.begin()&&Keypad.gpioRecovery());
 Keypad.setInputContext(BPCInput::Context::Text);send("keypad fifo\r\n");assert(!Keypad.gpioRecovery()&&BackendPrefs::mode()==2&&Keypad.inputContext()==BPCInput::Context::Text);
 send("KEYPAD GPIO\n");assert(Keypad.gpioRecovery()&&BackendPrefs::mode()==1);send("keypad auto\r");assert(Keypad.automaticDetection()&&Keypad.detectingBackend());send("keypad status\n");assert(Serial.log.find("saved=AUTO")!=std::string::npos);
 send("keypad gpio extra\n");assert(BackendPrefs::mode()==3);send("[UART RX OK] keypad fifo\n");assert(BackendPrefs::mode()==3);
 send("keypad fifoXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\n");assert(BackendPrefs::mode()==3&&Serial.log.find("Command too long")!=std::string::npos);
 BackendPrefs::failWrite()=true;send("keypad fifo\n");assert(BackendPrefs::mode()==3&&Serial.log.find("save/start failed")!=std::string::npos);BackendPrefs::failWrite()=false;
 send("keypad gpio\n",shortcut);assert(Keypad.gpioRecovery()&&legacy==0);send("qr",shortcut);assert(legacy==2);send("keypad reset\n");assert(Keypad.gpioRecovery());send("pc ping\n");assert(Serial.log.find("PuTTY")!=std::string::npos);
 puts("PASS app UART with actual shared driver: GPIO/FIFO/AUTO/status/reset persisted, text context retained, CRLF/case, malformed/pasted/overflow rejection, save failure, image-viewer q/r compatibility and recovery warning");}
