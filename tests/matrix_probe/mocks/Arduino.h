#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string>
#include <initializer_list>
extern uint32_t now;inline uint32_t millis(){return now;}
struct SerialMock {std::string text;void println(const char* s){text+=s;text+='\n';}void printf(const char* f,...){char b[400];va_list a;va_start(a,f);vsnprintf(b,sizeof(b),f,a);va_end(a);text+=b;}};extern SerialMock Serial;
