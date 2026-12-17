#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#define CONFIG_IDF_TARGET_ESP32S3 1
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define TFT_BLACK 0
#define SSD1306_WHITE 1
inline uint32_t nowMs=10000;inline uint32_t millis(){return nowMs;}
inline std::map<int,int> levels;inline unsigned pinWrites=0;inline bool holds[48]={},deepHold=false,sdEnded=false,wifiOff=false,enteredSleep=false,ext0=false,configureFail=false,restoreCalled=false;
inline int digitalRead(int p){return levels.count(p)?levels[p]:HIGH;}inline void digitalWrite(int p,int v){assert(p==5||p==6||p==16);levels[p]=v;++pinWrites;}
inline void pinMode(int p,int mode){assert(mode==INPUT||p==5||p==6);}
struct SerialMock {std::string log;void println(const char* t){log+=t;}template<class...T>void printf(const char* f,T...a){char b[200];snprintf(b,sizeof(b),f,a...);log+=b;}void flush(){}};inline SerialMock Serial;
struct Gfx {
 bool swap=false;unsigned images=0;std::vector<uint16_t> pixels=std::vector<uint16_t>(320*240);
 bool getSwapBytes(){return swap;}void setSwapBytes(bool on){swap=on;}void resetViewport(){}
 void pushImage(int xx,int yy,int w,int h,uint16_t* p){assert(swap);++images;for(int y=0;y<h;++y)for(int x=0;x<w;++x){assert(xx+x>=0&&xx+x<320&&yy+y>=0&&yy+y<240);pixels[(yy+y)*320+xx+x]=p[y*w+x];}}
 void fillScreen(int c){std::fill(pixels.begin(),pixels.end(),c);}
 void fillRect(int xx,int yy,int w,int h,int c){for(int y=std::max(0,yy);y<std::min(240,yy+h);++y)for(int x=std::max(0,xx);x<std::min(320,xx+w);++x)pixels[y*320+x]=c;}void setTextFont(int){}void setTextWrap(bool,bool=false){}void setTextSize(int){}void setTextColor(int,int=0){}void setCursor(int,int){}void print(const char*){}void println(const char*){}void clearDisplay(){}void writecommand(uint8_t){}
};inline Gfx tft,display;inline bool oledOK=true,sdCardOK=true;inline uint8_t oledAddress=0x3c;
inline bool displaysReady(){return digitalRead(16)==HIGH;}inline bool presentOLED(bool=false){return true;}
struct SDMock {void end(){sdEnded=true;}};inline SDMock SD;
struct KeypadMock {bool gpio=false;bool gpioRecovery(){return gpio;}bool held=false,wakeReady=true;unsigned begins=0,prepares=0;bool isSwitchPressed(uint8_t sw){assert(sw==21);return held;}bool begin(){++begins;restoreCalled=true;return true;}bool prepareEnterWake(){++prepares;return wakeReady;}};inline KeypadMock Keypad;
using esp_err_t=int;constexpr int ESP_OK=0,ESP_SLEEP_WAKEUP_ALL=0,ESP_SLEEP_WAKEUP_EXT0=1,ESP_SLEEP_WAKEUP_TIMER=2;
enum gpio_num_t{GPIO_NUM_5=5,GPIO_NUM_6=6,GPIO_NUM_15=15,GPIO_NUM_16=16};
inline void gpio_deep_sleep_hold_dis(){deepHold=false;}inline void gpio_hold_dis(gpio_num_t p){assert(p==5||p==6||p==16);holds[p]=false;}
inline void rtc_gpio_deinit(gpio_num_t p){assert(p==15);}inline int wakeCause=ESP_SLEEP_WAKEUP_EXT0;inline int esp_sleep_get_wakeup_cause(){return wakeCause;}
inline void esp_sleep_disable_wakeup_source(int){ext0=false;}
inline int esp_sleep_enable_ext0_wakeup(gpio_num_t p,int value){assert(p==15&&value==0);ext0=!configureFail;return configureFail?1:0;}
inline void gpio_hold_en(gpio_num_t p){assert(p==5||p==6||p==16);holds[p]=true;}inline void gpio_deep_sleep_hold_en(){deepHold=true;}
inline void rtc_gpio_pullup_en(gpio_num_t p){assert(p==15);}inline void rtc_gpio_pulldown_dis(gpio_num_t p){assert(p==15);}
struct SleepEntered{};inline void esp_deep_sleep_start(){enteredSleep=true;throw SleepEntered();}
#define WIFI_OFF 0
struct WiFiMock{bool mode(int n){assert(n==0);wifiOff=true;return true;}};inline WiFiMock WiFi;

#define RTC_DATA_ATTR
inline bool timerArmed=false;inline int esp_sleep_enable_timer_wakeup(uint64_t us){assert(us==20000000ULL);timerArmed=true;return 0;}
inline unsigned ccMV=0;inline uint32_t analogReadMilliVolts(int){return ccMV;}
inline void delay(unsigned n){nowMs+=n;}inline void delayMicroseconds(unsigned){}
struct ESPMock{void restart(){throw SleepEntered();}};inline ESPMock ESP;
