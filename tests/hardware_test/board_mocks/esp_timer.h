#pragma once
#include <cstdint>
#include <cstring>
#include "freertos/FreeRTOS.h"
extern uint32_t ticks;
constexpr int ESP_OK=0,ESP_TIMER_TASK=0;
struct FakeTimer;using esp_timer_handle_t=FakeTimer*;
struct esp_timer_create_args_t {void(*callback)(void*);void* arg;int dispatch_method;const char* name;bool skip_unhandled_events;};
struct FakeTimer{esp_timer_create_args_t args{};bool active=false;uint64_t next=0,period=0;};inline FakeTimer testTimer,encoderTestTimer;inline bool timerPaused=false,timerStartFails=false,timerCreateFails=false;
inline int64_t esp_timer_get_time(){return ticks;}
inline int esp_timer_create(const esp_timer_create_args_t* a,esp_timer_handle_t* h){if(timerCreateFails)return -1;auto& timer=std::strcmp(a->name,"stern-encoder")==0?encoderTestTimer:testTimer;timer.args=*a;*h=&timer;return 0;}
inline int esp_timer_start_periodic(esp_timer_handle_t h,uint64_t p){if(timerStartFails||h->active)return -1;h->active=true;h->period=p;h->next=ticks+p;return 0;}
inline bool esp_timer_is_active(esp_timer_handle_t h){return h&&h->active;}
inline int esp_timer_stop(esp_timer_handle_t h){h->active=false;return 0;}
inline void dispatchTimer(){
 if(timerPaused)return;
 if(encoderTestTimer.active&&ticks>=encoderTestTimer.next){
  const uint32_t now=ticks;
  if(ticks>=encoderTestTimer.next+encoderTestTimer.period){
   ticks-=encoderTestTimer.period;timerTask=true;encoderTestTimer.args.callback(encoderTestTimer.args.arg);timerTask=false;ticks=now;
  }
  encoderTestTimer.next=ticks+encoderTestTimer.period;timerTask=true;encoderTestTimer.args.callback(encoderTestTimer.args.arg);timerTask=false;ticks=now;
 }
 if(testTimer.active&&ticks>=testTimer.next){testTimer.next=ticks+testTimer.period;timerTask=true;testTimer.args.callback(testTimer.args.arg);timerTask=false;}
}
