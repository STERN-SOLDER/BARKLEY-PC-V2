#pragma once
#include "sdk.h"
using TaskHandle_t=void*;
constexpr int pdPASS=1;
struct TickEnd{};
inline void (*workerFn)(void*)=nullptr;inline bool taskFail=false,taskAlive=false;
inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*,unsigned stack,void*,unsigned priority,TaskHandle_t* out,int core){assert(stack==4096&&priority==3&&core==0);if(taskFail)return 0;workerFn=f;*out=(void*)1;taskAlive=true;return 1;}
inline void vTaskDelay(unsigned n){assert(n==1);throw TickEnd();}
inline void vTaskDelete(TaskHandle_t){assert(taskAlive);taskAlive=false;}
