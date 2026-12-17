#pragma once
#include "sdk.h"
using TaskHandle_t = void*;
constexpr int pdPASS = 1;
struct TickEnd {};
inline void (*workerFn)(void*) = nullptr;
inline bool taskFail = false, taskAlive = false, runningWorker = false;
inline unsigned workerSelfDeletes = 0;

inline int xTaskCreatePinnedToCore(void(*fn)(void*), const char*, unsigned stack,
                                  void*, unsigned priority, TaskHandle_t* out, int core) {
    assert(stack == 4096 && priority == 3 && core == 0 && !taskAlive);
    if (taskFail) return 0;
    workerFn = fn;
    taskAlive = true;
    if (out) *out = (void*)1;
    return pdPASS;
}

inline void vTaskDelay(unsigned ticks) {
    assert(ticks == 1);
    if (runningWorker || !taskAlive) throw TickEnd{};
    runningWorker = true;
    try {
        workerFn(nullptr);
        assert(false);
    } catch (TickEnd&) {
        runningWorker = false;
        if (taskAlive) throw;
    }
}

inline void vTaskDelete(TaskHandle_t task) {
    assert(!task && taskAlive && runningWorker);
    ++workerSelfDeletes;
    taskAlive = false;
    throw TickEnd{};
}
