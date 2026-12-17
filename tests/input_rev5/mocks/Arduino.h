#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <deque>
#include <string>
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
struct SerialMock {std::deque<char> input;std::string log;int available(){return input.size();}char read(){char c=input.front();input.pop_front();return c;}void println(const char* text=""){log+=text;log+='\n';}template<class... T> void printf(const char* f,T...args){char b[512];snprintf(b,sizeof(b),f,args...);log+=b;}}; extern SerialMock Serial;
void digitalWrite(int,int);void pinMode(int,int);int digitalRead(int);void delay(unsigned);inline void delayMicroseconds(unsigned){}uint32_t micros();uint32_t millis();

namespace S3Board {inline bool& testScreenOff(){static bool off=false;return off;}inline bool screenOffByButton(){return testScreenOff();}inline void setScreenEnabled(bool enabled){testScreenOff()=!enabled;}}
