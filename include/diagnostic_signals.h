#pragma once
#include <stdint.h>
                                                                             
struct DiagnosticSignal {
    bool initialized = false, candidate = false, stable = false, sawLow = false, sawHigh = false;
    uint32_t changedAt = 0, transitions = 0;
    bool sample(bool level, uint32_t now) {
        if (!initialized) {
            initialized = true; candidate = stable = level; changedAt = now;
            sawLow = !level; sawHigh = level; return false;
        }
        if (level != candidate) { candidate = level; changedAt = now; }
        if (candidate == stable || uint32_t(now-changedAt) < 30) return false;
        stable = candidate; ++transitions; sawLow |= !stable; sawHigh |= stable;
        return true;
    }
};
