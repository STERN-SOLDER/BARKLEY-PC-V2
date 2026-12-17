#include <sys/time.h>
#include "Preferences.h"
#include "esp_system.h"
#include <cstdarg>
struct ClockSerial {std::string log;void println(const char* t){log+=t;log+="\n";}template<class...T>void printf(const char* f,T...a){char b[200];snprintf(b,sizeof(b),f,a...);log+=b;}}Serial;
#define settimeofday(...) 0
#include "../../src/clock_service.cpp"
#undef settimeofday
int main(){
 char date[12],time[12];ClockService::date(date,sizeof(date));assert(!strcmp(date,"--.--.----"));
 assert(!ClockService::sync(0,0,"UTC"));assert(ClockService::sync(1709164800000ULL,0,"UTC"));ClockService::date(date,sizeof(date));assert(!strcmp(date,"29.02.2024"));
 ClockService::text(time,sizeof(time));assert(!strcmp(time,"00:00:00"));nowMs+=86400000;ClockService::date(date,sizeof(date));assert(!strcmp(date,"01.03.2024"));
 ClockService::valid=false;ClockService::started=false;ClockService::begin();ClockService::date(date,sizeof(date));assert(!strcmp(date,"01.03.2024"));resetCause=ESP_RST_POWERON;ClockService::valid=false;ClockService::started=false;ClockService::begin();ClockService::date(date,sizeof(date));assert(!strcmp(date,"--.--.----"));
 assert(ClockService::sync(1709164800000ULL,-300,"UTC-5"));ClockService::date(date,sizeof(date));assert(!strcmp(date,"28.02.2024"));
 ClockService::started=false;ClockService::valid=false;ClockService::begin();assert(!ClockService::nowMillis());
 assert(!ClockService::serialCommand("pc ping"));assert(ClockService::serialCommand("time sync 1796006400000 60 Europe/Zurich"));assert(Serial.log.find("STERN_TIME_OK ")!=std::string::npos&&ClockService::nowMillis()==1796006400000ULL);
 auto anchor=blobs["bpc-clock/anchor"];ClockService::begin();assert(blobs["bpc-clock/anchor"]==anchor&&ClockService::nowMillis()==1796006400000ULL);auto before=ClockService::nowMillis();assert(ClockService::serialCommand("time sync 1 60 Europe/Zurich")&&ClockService::nowMillis()==before);assert(Serial.log.find("STERN_TIME_ERROR")!=std::string::npos);
 puts("PASS actual common clock: DD.MM.YYYY, leap-day rollover, offset date boundary, retained soft-reset anchor, honest unknown date after full power loss");
}
