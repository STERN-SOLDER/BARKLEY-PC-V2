#pragma once
#include <sys/time.h>
constexpr int SNTP_OPMODE_POLL=0;
inline void (*timeCallback)(timeval*)=nullptr;
inline void sntp_stop(){}inline void sntp_setoperatingmode(int){}inline void sntp_setservername(int,char*){}inline void sntp_set_time_sync_notification_cb(void(*cb)(timeval*)){timeCallback=cb;}inline void sntp_init(){}
