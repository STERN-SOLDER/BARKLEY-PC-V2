#pragma once
#include "sdk.h"
constexpr unsigned portMAX_DELAY=0xffffffffu;
#define pdMS_TO_TICKS(x) (x)
using SemaphoreHandle_t=bool*;
inline bool semaphoreFail=false;
inline SemaphoreHandle_t xSemaphoreCreateMutex(){return semaphoreFail?nullptr:new bool(false);}
inline void xSemaphoreTake(SemaphoreHandle_t s,unsigned){assert(s&&!*s);*s=true;}
inline void xSemaphoreGive(SemaphoreHandle_t s){assert(s&&*s);*s=false;}
inline void vSemaphoreDelete(SemaphoreHandle_t s){assert(!*s);delete s;}
