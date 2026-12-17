#pragma once
#include "FreeRTOS.h"
struct TestMutex{int depth=0;bool timer=false;};using SemaphoreHandle_t=TestMutex*;
inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(){static TestMutex m;return &m;}
inline int xSemaphoreTakeRecursive(SemaphoreHandle_t m,TickType_t){if(m->depth&&m->timer!=timerTask)return pdFALSE;m->timer=timerTask;++m->depth;return pdTRUE;}
inline void xSemaphoreGiveRecursive(SemaphoreHandle_t m){--m->depth;}
