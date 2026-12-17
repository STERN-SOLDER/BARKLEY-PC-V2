#pragma once
#include "input_rev5.h"
struct {bool gpio=true,automatic=false,pending=false;uint32_t held=0;BPCInput::Mode mode=BPCInput::Mode::Default;
 bool isSwitchPressed(unsigned sw){return held&(1u<<sw);}bool gpioRecovery(){return gpio;}bool automaticDetection(){return automatic;}bool detectingBackend(){return pending;}BPCInput::Mode inputMode(){return mode;}const char* inputModeName(){return BPCInput::modeName(mode);}bool ready(){return true;}const char* backendStatus(){return pending?"Checking FIFO / press a key":"Manual selection";}const char* keyName(KeyCode key){return key==KEY_ESC?"ESC":key==KEY_ENTER?"ENTER":key==KEY_FN?"FN":"KEY";}
} inline Keypad;
