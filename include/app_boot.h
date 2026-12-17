#pragma once
#include <Arduino.h>

namespace AppBoot {
constexpr const char* SHELL_ROLE = "STERN_SHELL_V1";
constexpr const char* IMAGES_ROLE = "STERN_IMAGES_V1";
                                                                        
bool armShellReturn(char* error, size_t capacity);
bool returnToShell(char* error, size_t capacity);
}
