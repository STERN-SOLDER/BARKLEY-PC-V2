#pragma once
#include <stddef.h>
#include <stdint.h>
namespace ClockService {
void begin();
bool serialCommand(const char* command);
bool sync(uint64_t unixMillis, int offsetMinutes, const char* zone);
uint64_t nowMillis();                                             
void text(char* out, size_t capacity);
void date(char* out,size_t capacity);
int offsetMinutes();
const char* zone();
}
