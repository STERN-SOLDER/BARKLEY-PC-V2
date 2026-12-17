#include "clock_service.h"
#include "clock_protocol.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_private/esp_clk.h>
#include <soc/rtc.h>
#include <sys/time.h>
#include <time.h>
#include <string.h>

namespace ClockService {
namespace {
struct Anchor {
    uint64_t epoch, ticks;
    uint32_t calibration, magic;
    int32_t offset;
    char zone[40];
    uint32_t checksum;
};
Anchor a = {};
bool valid = false;
bool started = false;
uint32_t checksum(const Anchor& item) {
    uint32_t h = 2166136261U;
    const auto* p = reinterpret_cast<const uint8_t*>(&item);
    for (size_t i = 0; i < offsetof(Anchor, checksum); ++i) h = (h ^ p[i]) * 16777619U;
    return h;
}
void timezone() {
    const char* rule = nullptr;
    if (!strncmp(a.zone, "Europe/", 7) &&
        (strstr(a.zone,"Zurich") || strstr(a.zone,"Berlin") || strstr(a.zone,"Paris") ||
         strstr(a.zone,"Rome") || strstr(a.zone,"Vienna") || strstr(a.zone,"Warsaw")))
        rule = "CET-1CEST,M3.5.0/2,M10.5.0/3";
    if (!strcmp(a.zone, "Europe/Kyiv") || !strcmp(a.zone, "Europe/Kiev"))
        rule = "EET-2EEST,M3.5.0/3,M10.5.0/4";
    char fixed[24];
    if (!rule) {
        const int mins = abs(a.offset);
        snprintf(fixed, sizeof(fixed), "LOC%c%d:%02d", a.offset >= 0 ? '-' : '+', mins / 60, mins % 60);
        rule = fixed;
    }
    setenv("TZ", rule, 1); tzset();
}
}
void begin() {
    if(started)return;started=true;
    Preferences p;
    if (!p.begin("bpc-clock", false)) return;
    const auto reset = esp_reset_reason();
    if (reset == ESP_RST_POWERON || reset == ESP_RST_BROWNOUT || reset == ESP_RST_UNKNOWN) {
        p.remove("anchor"); p.end(); return;
    }
    if (p.getBytesLength("anchor") == sizeof(a) && p.getBytes("anchor", &a, sizeof(a)) == sizeof(a) &&
        a.magic == 0x42504331 && a.checksum == checksum(a) && a.calibration &&
        a.zone[sizeof(a.zone)-1] == 0 && a.offset >= -840 && a.offset <= 840 &&
        a.epoch >= 1704067200000ULL && rtc_time_get() >= a.ticks) {
        valid = true; timezone();
        const uint64_t ms = nowMillis();
        timeval tv = {time_t(ms / 1000), suseconds_t(ms % 1000 * 1000)};
        settimeofday(&tv, nullptr);
    }
    p.end();
}
bool sync(uint64_t ms, int offset, const char* zoneName) {
    if (ms < 1704067200000ULL || ms > 4102444800000ULL || offset < -840 || offset > 840) return false;
    char zoneCopy[40]; strlcpy(zoneCopy, zoneName ? zoneName : "", sizeof(zoneCopy));
    a = {}; a.magic = 0x42504331; a.epoch = ms; a.ticks = rtc_time_get();
    a.calibration = esp_clk_slowclk_cal_get(); a.offset = offset;
    strlcpy(a.zone, zoneCopy, sizeof(a.zone));
    a.checksum = checksum(a); valid = a.calibration != 0;
    if (!valid) return false;
    timezone();
    timeval tv = {time_t(ms / 1000), suseconds_t(ms % 1000 * 1000)};
    settimeofday(&tv, nullptr);
    Preferences p;
    if (p.begin("bpc-clock", false)) {
        p.putBytes("anchor", &a, sizeof(a)); p.end();
    }
    return true;
}
bool serialCommand(const char* command){
    if(!command)return false;
    if(!strcmp(command,"time status")){
        Serial.printf("STERN_TIME_STATUS %llu %d %s\r\n",(unsigned long long)nowMillis(),offsetMinutes(),zone());return true;
    }
    if(strncmp(command,"time sync",9))return false;
    ClockProtocol::Request request;
    if(!ClockProtocol::parse(command,request)){Serial.println("STERN_TIME_ERROR invalid command");return true;}
    begin();
    if(!sync(request.millis,request.offset,request.zone)){Serial.println("STERN_TIME_ERROR clock sync failed");return true;}
    Serial.printf("STERN_TIME_OK %llu %d %s\r\n",(unsigned long long)nowMillis(),offsetMinutes(),zone());return true;
}
uint64_t nowMillis() {
    if (!valid) return 0;
    const uint64_t ticks = rtc_time_get();
    if (ticks < a.ticks) { valid = false; return 0; }
    const uint64_t delta = ticks - a.ticks;
    const uint64_t micros = (delta >> 19) * a.calibration + ((delta & 0x7ffff) * a.calibration >> 19);
    return a.epoch + micros / 1000;
}
void text(char* out, size_t capacity) {
    const uint64_t ms = nowMillis();
    if (!ms) { snprintf(out, capacity, "--:--:--"); return; }
    const time_t seconds = ms / 1000; tm local = {};
    localtime_r(&seconds, &local); strftime(out, capacity, "%H:%M:%S", &local);
}
void date(char* out,size_t capacity){const uint64_t ms=nowMillis();if(!ms){snprintf(out,capacity,"--.--.----");return;}const time_t seconds=ms/1000;tm local={};localtime_r(&seconds,&local);strftime(out,capacity,"%d.%m.%Y",&local);}
int offsetMinutes() { return a.offset; }
const char* zone() { return a.zone; }
}
