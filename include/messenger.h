#pragma once
#include <stdint.h>

namespace Messenger {
void begin(uint16_t accent, uint16_t muted);
bool poll();
void close();
}
