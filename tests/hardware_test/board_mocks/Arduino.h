#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <algorithm>
using std::min;
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
struct SerialMock { void println(const char* = "") {} template<class... T> void printf(const char*,T...) {} }; extern SerialMock Serial;
void digitalWrite(int,int);void pinMode(int,int);int digitalRead(int);void delay(unsigned);void delayMicroseconds(unsigned);uint32_t micros();uint32_t millis();

uint32_t analogReadMilliVolts(int);
