#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "keypad_gpio.h"
namespace GPIOInput {
struct WireIO {
 uint8_t address;
 bool write(uint8_t r,uint8_t v){Wire.beginTransmission(address);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;}
 bool read(uint8_t r,uint8_t& v){Wire.beginTransmission(address);Wire.write(r);if(Wire.endTransmission(false)||Wire.requestFrom(address,uint8_t(1))!=1)return false;v=uint8_t(Wire.read());return true;}
 void settle(){delayMicroseconds(80);}
};
}
