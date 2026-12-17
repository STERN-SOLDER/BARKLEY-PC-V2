#include "system_settings.h"
namespace SystemSettings {bool reversed=false;bool encoderReversed(){return reversed;}}
namespace SleepService {bool armed(){return false;}}
#include <Arduino.h>
#include <Wire.h>
#include <deque>
#include <Preferences.h>
#include <vector>
#include <cassert>
#include "keypad.h"
#include "s3_board.h"
std::deque<int> keyEvents,encoderEvents;TwoWire Wire;SerialMock Serial;
uint8_t keyRegs[48]={};bool failConfig=false;uint32_t clockMs=0;
uint32_t millis(){return clockMs;}void delay(unsigned ms){clockMs+=ms;}
void TwoWire::begin(int a,int b,int speed){assert(a==8&&b==9&&speed==100000);}
unsigned hapticRequests=0;
namespace S3Board {void buttonHaptic(){}
 void poll(){}void pollEncoder(){}int encoderPending(){return !encoderEvents.empty();}
 int takeEncoderStep(){int d=encoderEvents.front();encoderEvents.pop_front();return d;}
 void menuHaptic(){++hapticRequests;}
}
namespace BoardDiagnostics {
 bool capture=false,test=false;unsigned matrixCount=0;
 bool inputCapture(){return capture;}bool activeTest(){return test;}
 void matrixEvent(uint8_t,uint8_t,uint8_t){++matrixCount;}
}
namespace HardwareTest {
 std::vector<BPCInput::Event> events;
 void matrix(uint8_t,uint8_t,uint8_t){}
 void input(const BPCInput::Event& e){events.push_back(e);}
 bool active(){return true;}
}
enum class Screen {Commands,Terminal,Keyboard,HardwareTest,DeepSleep,Settings,Network,KeyboardGuide,KeyboardMenu,Messenger};Screen screen=Screen::Commands;
uint32_t lastKeyPoll=0;bool pageFresh=false,dirty=false,oledDirty=false;
std::vector<KeyCode> actions;
void header(){}bool displaysReady(){return true;}void go(Screen s){screen=s;}
void onKey(KeyCode key){actions.push_back(key);}

namespace KeyboardGuide {bool input(const BPCInput::Event&){return false;}}
namespace NetworkApp {bool editing(){return false;}bool input(const BPCInput::Event&){return false;}}

namespace MatrixProbe {bool running=false;bool active(){return running;}}

namespace KeyboardTest {void matrix(uint8_t){}bool input(const BPCInput::Event&){return false;}}

namespace ShellSounds {enum class Effect{Encoder,Enter};unsigned encoder=0,enter=0;void play(Effect e){if(e==Effect::Encoder)++encoder;else ++enter;}}
