#ifndef KEYPAD_H
#define KEYPAD_H

#include <Arduino.h>
#include <Adafruit_TCA8418.h>

#if CONFIG_IDF_TARGET_ESP32S3
#define KEYPAD_ROWS 4
#define KEYPAD_COLS 6
#else
#define KEYPAD_ROWS 5
#define KEYPAD_COLS 10
#endif
#define MULTITAP_TIMEOUT 500        

#include "key_codes.h"
#include "input_rev5.h"
#include "screen_wake.h"
#include "keyboard_backend.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "keypad_gpio.h"
#endif

class KeypadManager {
public:
  KeypadManager();
  bool begin();
                                                                                   
  bool prepareEnterWake();
                                                                             
                                                                        
  void prepareHandoff();
                                                                                        
  void setInputContext(BPCInput::Context context);
  BPCInput::Context inputContext() const;
  BPCInput::Mode inputMode() const;
  const char* inputModeName() const;
  bool readInput(BPCInput::Event& event);
  bool isSwitchPressed(uint8_t sw) const;
  const BPCInput::Event& lastInput() const { return _lastInput; }
  static KeyCode legacyKey(KeyCode key) { return BPCInput::legacyKey(key); }

  bool setGPIORecovery(bool enabled);
  bool setBackend(KeyboardBackend::Mode mode);
  bool setAutomaticDetection(bool enabled);
  KeyboardBackend::Mode backendMode() const { return _backendMode; }
  bool automaticDetection() const { return _backendMode==KeyboardBackend::Mode::Automatic; }
  bool detectingBackend() const { return _autoPending; }
  const char* backendStatus() const;
  bool gpioRecovery() const { return _gpioMode; }
  bool ready() const { return _ready; }
  uint8_t address() const { return _address; }
  uint8_t lastRow() const { return _lastRow; }
  uint8_t lastCol() const { return _lastCol; }
                                                                               
  uint8_t lastRawEvent() const { return _lastRawEvent; }
  int lastEncoderStep() const { return _lastEncoderStep; }
  KeyCode keyAt(uint8_t row, uint8_t col) const {
    return row < KEYPAD_ROWS && col < KEYPAD_COLS ? _map[row][col] : KEY_NONE;
  }
  const char* keyName(KeyCode key) const;
  void flush();
  KeyCode getKey();
  bool isPressed(KeyCode key);
  char getChar();
  int available(bool serviceBoard = true);
  void setEncoderHaptics(bool enabled) { _encoderHaptics = enabled; }
  bool encoderHapticsEnabled() const { return _encoderHaptics; }
  int getEvent();

  bool isShiftPressed() const { return _shift; }
  bool isCtrlPressed()  const { return _ctrl; }
  bool isAltPressed()   const { return _alt; }
  bool isFnPressed()    const { return _fn; }
  bool isCapsLockOn()   const { return _capsLock; }
  bool isMultiTap()     const { return _isMultiTap; }                  

private:
  Adafruit_TCA8418 _keypad;
  BPCInput::Engine _input;
  ScreenWakeGesture _screenWake;
  BPCInput::Event _lastInput;

  bool _gpioMode=false,_gpioSleeping=false;
  KeyboardBackend::Mode _backendMode=KeyboardBackend::Mode::GPIO;
  bool _autoPending=false,_autoVerified=false,_autoSetupFailed=false;
  uint32_t _autoStarted=0;
#if CONFIG_IDF_TARGET_ESP32S3
  GPIOInput::Scanner _gpio;
  bool pollGPIO();
  bool beginBackend(bool gpio);
  bool fallbackGPIO(bool setupFailed=false);
  void observeNative(uint8_t raw);
  void pollAutomatic();
#endif
  bool _ready = false;
  bool _handoff = false;
  uint32_t _lastRecovery=0;
  uint8_t _address = 0;
  uint8_t _lastRow = 0, _lastCol = 0;
  uint8_t _lastRawEvent = 0;
  int8_t _lastEncoderStep = 0;
  bool _encoderHaptics = true;
  uint8_t _rows;
  uint8_t _cols;
  KeyCode _map[KEYPAD_ROWS][KEYPAD_COLS];

  bool _pressed[KEY_COUNT];

  bool _shift, _ctrl, _alt, _fn, _capsLock;
  KeyCode _lastKeyCode;
  unsigned long _lastKeyTime;
  int _tapIndex;
  char _lastChar;
  bool _isMultiTap;                    

  void drainEvents();
  bool parkScanner();

  void initMap();
  void updateModifiers(KeyCode code, bool pressed);
  int getSymbolIndex(KeyCode code);
  char getSymbolForCode(KeyCode code, int index);
};

extern KeypadManager Keypad;

#endif
