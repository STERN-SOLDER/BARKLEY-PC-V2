#include "keypad.h"
#include "system_settings.h"
#include <Wire.h>
#include <string.h>
#include <ctype.h>
#include "hardware_config.h"
#include "input_status.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#include "keypad_gpio_wire.h"
#include <Preferences.h>
#endif

static const char* keySymbols[KEY_COUNT] = {
  "",                                      
  "",                                     
  "qQ1", "wW2", "eE3", "rR4", "tT5", "yY6", "uU7", "iI8", "oO9",        
  "",                                      
  "aA", "sS", "dD", "fF", "gG", "hH", "jJ", "kK", "lL{}",         
  "",                                        
  "zZ", "xX", "cC", "vV", "bB", "nN", "mM",         
  "<>",                                      
  ":;",                                          
  "",                                       
  "",                                      
  "",                                     
  "",                                            
  " ",                                       
  "!*%",                                        
  "()",                                            
  "\"",                                      
  "",                                              
  "pP0",                                 
  "[]",                                         
  "?/\\",                                             
  ".,",                                                                          
  "",                                   
  "",                                        
  "$",                                        
  "#@",                                    
  ""                                    
};

KeypadManager::KeypadManager() : _rows(KEYPAD_ROWS), _cols(KEYPAD_COLS),
  _shift(false), _ctrl(false), _alt(false), _fn(false), _capsLock(false),
  _lastKeyCode(KEY_NONE), _lastKeyTime(0), _tapIndex(0), _lastChar(0), _isMultiTap(false)
{
    for(int i=0;i<KEY_COUNT;i++) _pressed[i]=false;
    initMap();
}

bool KeypadManager::begin() {
#if CONFIG_IDF_TARGET_ESP32S3
                                                                              
                                                                             
                                                                                
  _backendMode=KeyboardBackend::Mode::GPIO;
  Preferences backend;
  if(backend.begin("stern-input",true)){
    const uint8_t selected=backend.getUChar("mode",uint8_t(KeyboardBackend::Mode::GPIO));backend.end();
    if(KeyboardBackend::valid(selected))_backendMode=KeyboardBackend::Mode(selected);
  }
  _autoPending=_autoVerified=_autoSetupFailed=false;
  const bool ok=beginBackend(_backendMode==KeyboardBackend::Mode::GPIO);
  if(!automaticDetection())return ok;
  if(!ok)return fallbackGPIO(true);
  _autoPending=true;_autoStarted=millis();
  Serial.println("Keyboard AUTO: checking FIFO for a real key event (2.5s); otherwise using GPIO. No event does not prove a fault.");
  return true;
#else
  Wire.begin(Pins::KEYPAD_SDA, Pins::KEYPAD_SCL, Pins::I2C_HZ);
  Wire.setTimeOut(30);
  const uint8_t addresses[] = {0x34, 0x35};
  for (uint8_t addr : addresses) {
    if (!_keypad.begin(addr, &Wire)) continue;
    _address = addr;
    _ready = _keypad.matrix(_rows, _cols);
    if (_ready) _keypad.flush();
    return _ready;
  }
  return false;
#endif
}

#if CONFIG_IDF_TARGET_ESP32S3
bool KeypadManager::beginBackend(bool gpio) {
  _lastRecovery=millis();_ready=false;_handoff=false;_gpioSleeping=false;_gpio.stop();
  _gpioMode=gpio;
  _input.reset();_screenWake.reset();_lastInput=BPCInput::Event();
  _shift=_ctrl=_fn=_alt=_capsLock=false;memset(_pressed,0,sizeof(_pressed));_lastRawEvent=0;_lastEncoderStep=0;
  Wire.begin(Pins::KEYPAD_SDA,Pins::KEYPAD_SCL,Pins::I2C_HZ);Wire.setTimeOut(30);
  for(unsigned attempt=0;attempt<3;++attempt){
   for(uint8_t addr:{uint8_t(0x34),uint8_t(0x35)}){
    if(!_keypad.begin(addr,&Wire))continue;
    _address=addr;
    if(_gpioMode){
     if(!parkScanner()){Serial.printf("TCA setup: GPIO park readback failed at address0x%02X.\r\n",addr);continue;}
     GPIOInput::WireIO io{_address};_ready=_gpio.begin(io,millis());
     if(_ready){Serial.println("TCA8418 GPIO recovery active:23 keys, same Rev05 mapping; native scanner bypassed.");return true;}
     Serial.printf("GPIO start failed: kind=%u reg=0x%02X expected=0x%02X read=0x%02X (1=write,2=read,3=readback).\r\n",_gpio.errorKind(),_gpio.errorRegister(),_gpio.errorExpected(),_gpio.errorActual());
     continue;
    }
                                                                      
                                                                          
    const bool fullScanner=_keypad.readRegister(0x1d)==0x0f&&_keypad.readRegister(0x1e)==0x3f&&_keypad.readRegister(0x1f)==0;
    _keypad.writeRegister(0x01,0);_keypad.writeRegister(0x03,0);
    for(uint8_t reg=0x1a;reg<=0x28;++reg)if(reg<0x1d||reg>0x1f)_keypad.writeRegister(reg,0);
    _keypad.writeRegister(0x2c,0);_keypad.writeRegister(0x2d,0);_keypad.writeRegister(0x2e,0);
    _keypad.enableDebounce();if(!fullScanner){_keypad.writeRegister(0x1f,0);_keypad.matrix(_rows,_cols);}
                                                                               
    for(unsigned n=0;n<16&&_keypad.available();++n)_keypad.getEvent();
    _keypad.writeRegister(0x02,0x1f);_keypad.writeRegister(0x01,1);
    _ready=_keypad.readRegister(0x1d)==0x0f&&_keypad.readRegister(0x1e)==0x3f&&_keypad.readRegister(0x1f)==0&&_keypad.readRegister(0x01)==1&&_keypad.available()==0;
    if(_ready){Serial.println("TCA8418 native4x6 restored (pre0.8.5 policy, no GPIO parking); INPUT Rev05 ENTER=SW21, FN cycles1/2/3.");return true;}
   }
   delay(5);
  }
  Serial.println("TCA8418 restore failed; input polling will retry.");return false;
}
bool KeypadManager::fallbackGPIO(bool setupFailed){
  _autoPending=false;_autoSetupFailed=setupFailed;
  const BPCInput::Context context=_input.context();
  const bool ok=beginBackend(true);_input.setContext(context);
  Serial.println(setupFailed?"Keyboard AUTO: FIFO setup failed; using GPIO.":"Keyboard AUTO: FIFO not verified; using GPIO. This is not a hardware diagnosis.");
  return ok;
}
void KeypadManager::observeNative(uint8_t raw){
  if(!_autoPending||_gpioMode)return;
  const unsigned id=raw&0x7f;
  if(id&&id<=80){const unsigned row=(id-1)/10,col=(id-1)%10;
    if(row<4&&col<6&&col*4+row!=11){_autoPending=false;_autoVerified=true;Serial.println("Keyboard AUTO: FIFO verified by a real matrix event.");return;}
  }
  if(uint32_t(millis()-_autoStarted)>=KeyboardBackend::VERIFY_MS)fallbackGPIO();
}
void KeypadManager::pollAutomatic(){
  if(_ready&&!_handoff&&!_gpioSleeping&&_autoPending&&uint32_t(millis()-_autoStarted)>=KeyboardBackend::VERIFY_MS&&_keypad.available()==0)fallbackGPIO();
}
#endif
const char* KeypadManager::backendStatus() const {
  if(!automaticDetection())return _ready?"Manual selection":"Scanner setup failed";
  if(_autoPending)return "Checking FIFO / press a key";
  if(_autoVerified)return "FIFO verified by a key event";
  return _autoSetupFailed?"GPIO / FIFO setup failed":"GPIO / FIFO not verified";
}

void KeypadManager::drainEvents(){
                                                                             
  for(unsigned n=0;n<16&&_keypad.available();++n)_keypad.getEvent();
  _keypad.writeRegister(0x02,0x1f);
}

bool KeypadManager::parkScanner(){
#if CONFIG_IDF_TARGET_ESP32S3
  _keypad.writeRegister(0x01,0);                                       
  _keypad.writeRegister(0x03,0);                                     
  _keypad.writeRegister(0x0f,0);_keypad.writeRegister(0x10,0);
  for(uint8_t reg=0x1a;reg<=0x1c;++reg)_keypad.writeRegister(reg,0);
  for(uint8_t reg=0x20;reg<=0x28;++reg)_keypad.writeRegister(reg,0);
  for(uint8_t reg=0x1d;reg<=0x1f;++reg)_keypad.writeRegister(reg,0);
  for(uint8_t reg=0x17;reg<=0x19;++reg)_keypad.writeRegister(reg,0);
  for(uint8_t reg=0x2c;reg<=0x2e;++reg)_keypad.writeRegister(reg,0);
                                                                              
  for(uint8_t reg=0x29;reg<=0x2b;++reg)_keypad.writeRegister(reg,0xff);
  delay(50);
  for(unsigned pass=0;pass<2;++pass)
    for(uint8_t reg=0x14;reg<=0x16;++reg)(void)_keypad.readRegister(reg);
  for(uint8_t reg=0x11;reg<=0x13;++reg)(void)_keypad.readRegister(reg);
  drainEvents();
                                                                           
                                                                         
  return _keypad.readRegister(0x01)==0&&
    _keypad.readRegister(0x1d)==0&&_keypad.readRegister(0x1e)==0&&_keypad.readRegister(0x1f)==0&&
    _keypad.readRegister(0x23)==0&&_keypad.readRegister(0x24)==0&&_keypad.readRegister(0x25)==0&&
    _keypad.readRegister(0x2c)==0&&_keypad.readRegister(0x2d)==0&&_keypad.readRegister(0x2e)==0;
#else
  return false;
#endif
}

void KeypadManager::prepareHandoff(){
#if CONFIG_IDF_TARGET_ESP32S3
  _autoPending=false;
  if(_ready){
   if(_gpioMode){if(!parkScanner())Serial.println("TCA8418 GPIO handoff readback failed; next boot will retry full setup.");}
   else drainEvents();                                                             
  }
  _gpio.stop();_ready=false;_handoff=true;
  _input.reset();_screenWake.reset();_lastInput=BPCInput::Event();
  _shift=_ctrl=_fn=_alt=_capsLock=false;
  memset(_pressed,0,sizeof(_pressed));_lastRawEvent=0;_lastEncoderStep=0;
#else
  flush();
#endif
}

bool KeypadManager::prepareEnterWake(){
#if CONFIG_IDF_TARGET_ESP32S3
                                                                              
  if(_autoPending&&!fallbackGPIO())return false;
  if(!_ready||_input.held(21))return false;
  if(_gpioMode){GPIOInput::WireIO io{_address};if(!GPIOInput::armWake(io))return false;_gpio.stop();return _gpioSleeping=true;}
                                                                                
                                                                                    
                                                                                 
                                                                     
  drainEvents();_input.clearHeld();
  return _keypad.readRegister(0x1D)==0x0f&&_keypad.readRegister(0x1E)==0x3f&&_keypad.readRegister(0x1F)==0&&_keypad.readRegister(0x01)==1;
#else
  return false;
#endif
}

void KeypadManager::flush() {
#if CONFIG_IDF_TARGET_ESP32S3
  if(_ready){if(_gpioMode)_gpio.flush();else drainEvents();}
  _input.clearHeld(); _lastInput=BPCInput::Event();
  _fn=false;
#else
  if(_ready)_keypad.flush();
#endif
  memset(_pressed, 0, sizeof(_pressed));
  _shift = _ctrl = _alt = false;
}
int KeypadManager::available(bool serviceBoard) {
#if CONFIG_IDF_TARGET_ESP32S3
  if(serviceBoard)S3Board::poll();
  if(!_ready&&!_handoff&&uint32_t(millis()-_lastRecovery)>=500)begin();
  pollAutomatic();
  if(_ready&&_gpioMode&&!_gpioSleeping)pollGPIO();
  return (_ready ? (_gpioMode?_gpio.available():_keypad.available()) : 0) + S3Board::encoderPending();
#else
  return _ready ? _keypad.available() : 0;
#endif
}
namespace InputStatus {uint8_t mode(){return uint8_t(Keypad.inputMode())+1;}}
int KeypadManager::getEvent() {
#if CONFIG_IDF_TARGET_ESP32S3
 if(_gpioMode){if(_ready&&!_gpioSleeping)pollGPIO();return _ready?_gpio.next():0;}
#endif
 const int raw=_ready?_keypad.getEvent():0;
#if CONFIG_IDF_TARGET_ESP32S3
 observeNative(uint8_t(raw));
#endif
 return raw;
}
bool KeypadManager::setGPIORecovery(bool enabled){
 return setBackend(enabled?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO);
}
bool KeypadManager::setAutomaticDetection(bool enabled){
 return setBackend(enabled?KeyboardBackend::Mode::Automatic:(_gpioMode?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO));
}
bool KeypadManager::setBackend(KeyboardBackend::Mode mode){
#if CONFIG_IDF_TARGET_ESP32S3
 if(!KeyboardBackend::valid(uint8_t(mode)))return false;
 Preferences p;if(!p.begin("stern-input",false))return false;
 const bool saved=p.putUChar("mode",uint8_t(mode))==1;p.end();
 if(!saved)return false;
 const auto context=_input.context();const bool ok=begin();_input.setContext(context);return ok;
#else
 (void)mode;return false;
#endif
}
#if CONFIG_IDF_TARGET_ESP32S3
bool KeypadManager::pollGPIO(){
 GPIOInput::WireIO io{_address};if(_gpio.poll(io,millis()))return true;
 _ready=false;_lastRecovery=millis();_input.clearHeld();_gpio.stop();
 Serial.println("GPIO keyboard I2C read/write failed; input cleared, retry in500ms.");return false;
}
#endif

void KeypadManager::initMap() {
  for (int r = 0; r < _rows; r++)
    for (int c = 0; c < _cols; c++)
      _map[r][c] = KEY_NONE;

#if CONFIG_IDF_TARGET_ESP32S3
                                                                                    
  for(uint8_t row=0;row<4;++row)for(uint8_t col=0;col<6;++col)
    _map[row][col]=BPCInput::Engine::physicalKey(col*4+row);
#else
  _map[0][0] = KEY_ESC;
  _map[0][1] = KEY_Q;  _map[0][2] = KEY_W;  _map[0][3] = KEY_E;  _map[0][4] = KEY_R;
  _map[0][5] = KEY_T;  _map[0][6] = KEY_Y;  _map[0][7] = KEY_U;  _map[0][8] = KEY_I;  _map[0][9] = KEY_O;

  _map[1][0] = KEY_TAB;
  _map[1][1] = KEY_A;  _map[1][2] = KEY_S;  _map[1][3] = KEY_D;  _map[1][4] = KEY_F;
  _map[1][5] = KEY_G;  _map[1][6] = KEY_H;  _map[1][7] = KEY_J;  _map[1][8] = KEY_K;  _map[1][9] = KEY_L;

  _map[2][0] = KEY_SHIFT;
  _map[2][1] = KEY_Z;  _map[2][2] = KEY_X;  _map[2][3] = KEY_C;  _map[2][4] = KEY_V;
  _map[2][5] = KEY_B;  _map[2][6] = KEY_N;  _map[2][7] = KEY_M;
  _map[2][8] = KEY_ANGLE;
  _map[2][9] = KEY_SEMICOLON;

  _map[3][0] = KEY_CTRL;
  _map[3][1] = KEY_ALT;
  _map[3][2] = KEY_FN;
  _map[3][3] = KEY_CAPS_LOCK;
  _map[3][4] = KEY_NONE;
  _map[3][5] = KEY_SPACE;
  _map[3][6] = KEY_NONE;
  _map[3][7] = KEY_SPECIAL1;
  _map[3][8] = KEY_PARENTHESIS;
  _map[3][9] = KEY_QUOTE;

  _map[4][0] = KEY_WIFI_TOGGLE;
  _map[4][1] = KEY_MENU;
  _map[4][2] = KEY_P;
  _map[4][3] = KEY_BRACKETS;
  _map[4][4] = KEY_QUESTION_SLASH;
  _map[4][5] = KEY_NONE;
  _map[4][6] = KEY_BACK;
  _map[4][7] = KEY_ENTER;
  _map[4][8] = KEY_DOLLAR;
  _map[4][9] = KEY_HASH_AT;
#endif
}

void KeypadManager::updateModifiers(KeyCode code, bool pressed) {
  switch (code) {
    case KEY_SHIFT:     _shift = pressed; break;
    case KEY_CTRL:      _ctrl  = pressed; break;
    case KEY_ALT:       _alt   = pressed; break;
    case KEY_FN:
      if (pressed) _fn = !_fn;                              
      break;
    case KEY_CAPS_LOCK:
      if (pressed) _capsLock = !_capsLock;
      break;
    default: break;
  }
}

int KeypadManager::getSymbolIndex(KeyCode code) {
  if (_fn)    return 2;                           
  if (_shift) return 1;                       
  if (_ctrl)  return 0;                               
  return (_capsLock ? 1 : 0) + (_tapIndex * 2);                               
}

char KeypadManager::getSymbolForCode(KeyCode code, int index) {
  if (code <= KEY_NONE || code >= KEY_COUNT) return 0;
  const char* str = keySymbols[code];
  if (!str || *str == '\0') return 0;
  int len = strlen(str);
  if (len == 0) return 0;
  if (index >= len) return 0;                                                         
  char ch = str[index];
  if (_capsLock && isalpha(ch)) ch = toupper(ch);
  return ch;
}

KeyCode KeypadManager::getKey() {
#if CONFIG_IDF_TARGET_ESP32S3
  BPCInput::Event event;
  if(!readInput(event)||!event.pressed())return KEY_NONE;
  return BPCInput::legacyKey(event.key);
#else
  _lastRawEvent=0;_lastEncoderStep=0;
  if (_ready && _keypad.available() > 0) {
    int k = _keypad.getEvent();
    _lastRawEvent=uint8_t(k);
    bool pressed = k & 0x80;
    k &= 0x7F;
    if (k == 0) return KEY_NONE;
    k--;

                                                                     
    uint8_t row = k / 10;
    uint8_t col = k % 10;
    _lastRow=row;_lastCol=col;
#if CONFIG_IDF_TARGET_ESP32S3
    if (_keypad.available()==0) _keypad.writeRegister(0x02,0x01);                               
#endif

    if (row < _rows && col < _cols) {
      KeyCode code = _map[row][col];
      if (code != KEY_NONE) {
        _lastRow = row;
        _lastCol = col;
        _pressed[code] = pressed;

        if (code == KEY_SHIFT || code == KEY_CTRL || code == KEY_ALT ||
            code == KEY_FN || code == KEY_CAPS_LOCK) {
          updateModifiers(code, pressed);
        }

        if (pressed) {
          unsigned long now = millis();
          bool isMultiTap = false;

                                                                  
          if (!_shift && !_fn && !_ctrl && !_alt && !_capsLock && code != KEY_CAPS_LOCK &&
              keySymbols[code] && strlen(keySymbols[code]) >= 3) {
            if (code == _lastKeyCode && (now - _lastKeyTime) < MULTITAP_TIMEOUT) {
              _tapIndex = (_tapIndex == 0) ? 1 : 0;
              isMultiTap = true;
            } else {
              _tapIndex = 0;
            }
            _lastKeyCode = code;
            _lastKeyTime = now;
          } else {
            _tapIndex = 0;
          }

          _isMultiTap = isMultiTap;

          int idx = getSymbolIndex(code);
          _lastChar = getSymbolForCode(code, idx);
          return code;
        }
      }
    }
  }
  _isMultiTap = false;
  return KEY_NONE;
#endif
}

char KeypadManager::getChar() { return _lastChar; }

bool KeypadManager::isPressed(KeyCode key) {
  if (key <= KEY_NONE || key >= KEY_COUNT) return false;
#if CONFIG_IDF_TARGET_ESP32S3
  return _input.legacyPressed(key);
#else
  return _pressed[key];
#endif
}

KeypadManager Keypad;
const char* KeypadManager::keyName(KeyCode key) const {
  static const char* const names[KEY_COUNT] = {
    "NONE", "ESC", "Q", "W", "E", "R", "T", "Y", "U", "I", "O",
    "TAB", "A", "S", "D", "F", "G", "H", "J", "K", "L",
    "SHIFT", "Z", "X", "C", "V", "B", "N", "M", "ANGLE", "SEMICOLON",
    "CTRL", "ALT", "FN", "CAPS LOCK", "SPACE", "SPECIAL1", "PARENTHESIS",
    "QUOTE", "WIFI", "P", "BRACKETS", "QUESTION/SLASH", "DOT/COMMA",
    "BACK", "ENTER", "DOLLAR", "HASH/AT", "MENU",
    "UP", "DOWN", "LEFT", "RIGHT", "CHAR"
  };
  return key >= KEY_NONE && key < KEY_COUNT ? names[key] : "UNKNOWN";
}

void KeypadManager::setInputContext(BPCInput::Context context) {
#if CONFIG_IDF_TARGET_ESP32S3
  _input.setContext(context);
#else
  (void)context;
#endif
}
BPCInput::Context KeypadManager::inputContext() const { return _input.context(); }
BPCInput::Mode KeypadManager::inputMode() const { return _input.mode(); }
const char* KeypadManager::inputModeName() const { return BPCInput::modeName(inputMode()); }
bool KeypadManager::isSwitchPressed(uint8_t sw) const {
#if CONFIG_IDF_TARGET_ESP32S3
  return _input.held(sw);
#else
  (void)sw;return false;
#endif
}
bool KeypadManager::readInput(BPCInput::Event& event) {
#if CONFIG_IDF_TARGET_ESP32S3
  pollAutomatic();
  _lastRawEvent=0;_lastEncoderStep=0;_lastChar=0;_isMultiTap=false;
  event=BPCInput::Event();bool result=false;
                                                                        
  if(_ready&&_gpioMode&&!_gpioSleeping)pollGPIO();
  if(_ready&&(_gpioMode?_gpio.available():_keypad.available())>0) {
    const uint8_t raw=uint8_t(_gpioMode?_gpio.next():_keypad.getEvent());_lastRawEvent=raw;
    if(!_gpioMode)observeNative(raw);
    const unsigned number=raw&0x7F;
    _lastRow=number?uint8_t((number-1)/10):0xFF;
    _lastCol=number?uint8_t((number-1)%10):0xFF;
    result=_input.feedFIFO(raw,event);
    if(result&&(event.pressed()||event.kind==BPCInput::Kind::ModeChanged))S3Board::buttonHaptic();
    if(!_gpioMode&&_keypad.available()==0)_keypad.writeRegister(0x02,0x01);
  } else {
    int step=S3Board::takeEncoderStep();if(SystemSettings::encoderReversed())step=-step;_lastEncoderStep=step;
    if(step){_lastRow=_lastCol=0xFF;result=_input.encoder(step,event);if(result&&_encoderHaptics)S3Board::menuHaptic();}
  }
  _shift=_input.shift();_ctrl=_input.ctrl();_fn=_input.fn();_alt=_capsLock=false;
  if(S3Board::screenOffByButton()){
    if(result&&event.source==BPCInput::Source::Matrix&&event.pressed()){
      if(_screenWake.press(event.sw,millis()))S3Board::setScreenEnabled(true);
      if(event.sw==15){event=BPCInput::Event();result=false;}
    }
  }else _screenWake.reset();
  _lastInput=event;
  if(result&&event.pressed())_lastChar=event.text;
  return result;
#else
                                                       
  event=BPCInput::Event();const KeyCode key=getKey();
  if(key==KEY_NONE)return false;
  event.kind=BPCInput::Kind::Press;event.key=key;event.text=getChar();
  _lastInput=event;return true;
#endif
}
