#pragma once
#include <stddef.h>
#include <stdint.h>

namespace AppLoader {
using Progress = void (*)(const char* phase, uint8_t percent);
                                                                              
bool launchImages(char* error, size_t capacity, Progress progress);
bool launch(const char* id, const char* role, char* error, size_t capacity, Progress progress);
}
