#include "sleep_service.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "hardware.h"
#include "keypad.h"
#include "s3_board.h"
#include "s3_diagnostics.h"
#include "status_led.h"
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <WiFi.h>
#include <Wire.h>
#include "system_settings.h"
#include "sleep_stats.h"
#include "battery_service.h"
#include "sleep_screen.h"
#include "sleep_raster.h"
#include "keypad_gpio_wire.h"
namespace SleepService {
namespace {
RTC_DATA_ATTR bool sleepGPIO=false;RTC_DATA_ATTR bool sleepOwned=false;RTC_DATA_ATTR uint32_t sleepMagic=0;
enum class Phase{Off,Release,Armed,Failed};Phase phase=Phase::Off;
uint32_t releasedAt=0,armedAt=0,previewAt=0;uint16_t fg=0xfe60,bg=0x9300;bool quiet=false;
void show(const char* title,const char* text){
 if(!displaysReady())return;
 tft.fillRect(1,24,318,196,TFT_BLACK);tft.setTextFont(1);tft.setTextWrap(false,false);tft.setTextSize(2);tft.setTextColor(fg,TFT_BLACK);tft.setCursor(12,44);tft.print(title);
 tft.setTextSize(1);tft.setCursor(12,85);tft.print(text);tft.setCursor(12,108);tft.print("Wake: ENTER SW21 / keyboard stays on");
 tft.setTextColor(bg,TFT_BLACK);tft.setCursor(12,132);tft.print("Charging circuit remains available");tft.setCursor(12,157);tft.print("Other fixed-rail chips cannot be gated");
 if(oledOK){display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(0,0);display.println("DEEP SLEEP");display.println(text);display.println("WAKE: ENTER SW21");presentOLED();}
}
SleepStats::Sample batterySample(){
 SleepStats::Sample s;uint8_t bytes[2]={};
 auto read=[&](uint8_t reg){Wire.beginTransmission(0x36);Wire.write(reg);if(Wire.endTransmission(false)||Wire.requestFrom(uint8_t(0x36),uint8_t(2))!=2)return false;bytes[0]=Wire.read();bytes[1]=Wire.read();return true;};
 if(read(2)){s.mv=uint32_t(uint16_t(bytes[0])<<8|bytes[1])*5/64;if(read(4)){s.soc=uint16_t(bytes[0])<<8|bytes[1];s.valid=s.mv>=2500&&s.mv<=4500&&s.soc<=25600;}}
 s.external=analogReadMilliVolts(7)>180||analogReadMilliVolts(10)>180;return s;
}
                                                                                
bool stableCable(bool& connected){
 int candidate=-1;for(int i=0;i<3;++i){const unsigned a=analogReadMilliVolts(7),b=analogReadMilliVolts(10);int v=(a>180||b>180)?1:((a<100&&b<100)?0:-1);if(v<0||(i&&v!=candidate))return false;candidate=v;if(i!=2)delay(2);}
 connected=candidate==1;return true;
}
void fail(const char* reason){SleepScreen::end();esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);Keypad.begin();phase=Phase::Failed;show("SLEEP UNAVAILABLE",reason);Serial.printf("Deep sleep: %s\r\n",reason);}
}
void bootRestore(){
 const bool owned=sleepOwned&&sleepMagic==0x534c5032;
 const int cause=esp_sleep_get_wakeup_cause();
 if(owned&&(cause==ESP_SLEEP_WAKEUP_EXT0||cause==ESP_SLEEP_WAKEUP_TIMER)){
                                                                               
                                                                               
                                                                                 
  Wire.begin(8,9,100000);Wire.setTimeOut(30);
  auto read=[](uint8_t addr,uint8_t reg,uint8_t& value){Wire.beginTransmission(addr);Wire.write(reg);if(Wire.endTransmission(false)||Wire.requestFrom(addr,uint8_t(1))!=1)return false;value=Wire.read();return true;};
  auto write=[](uint8_t addr,uint8_t reg,uint8_t value){Wire.beginTransmission(addr);Wire.write(reg);Wire.write(value);return Wire.endTransmission()==0;};
  bool enter=false,keyboardOK=false;uint8_t address=0;
  for(uint8_t candidate:{uint8_t(0x34),uint8_t(0x35)}){uint8_t cfg=0;if(read(candidate,1,cfg)&&cfg!=0xff){address=candidate;keyboardOK=true;break;}}
  if(keyboardOK&&sleepGPIO){
   uint8_t cfg=0,mask=0,dir=0,status=0,rows=0;keyboardOK=read(address,1,cfg)&&read(address,0x1a,mask)&&read(address,0x24,dir)&&cfg==2&&mask==2&&dir==32;
   if(keyboardOK){keyboardOK=read(address,0x11,status)&&read(address,0x14,rows);enter=(status&2)||!(rows&2);}
   if(keyboardOK)keyboardOK=write(address,2,31);
  }
  if(keyboardOK&&!sleepGPIO){uint8_t rows=0,cols=0,extra=0,cfg=0;keyboardOK=read(address,1,cfg)&&read(address,0x1d,rows)&&read(address,0x1e,cols)&&read(address,0x1f,extra)&&cfg==1&&rows==0x0f&&cols==0x3f&&extra==0;}
  for(unsigned pass=0;keyboardOK&&!sleepGPIO&&pass<4;++pass){
   uint8_t count=0;keyboardOK=read(address,3,count);
   for(unsigned n=0;keyboardOK&&n<(count&15)&&n<10;++n){uint8_t raw=0;keyboardOK=read(address,4,raw);if(raw==0x90)enter=true;}
   if(!keyboardOK)break;
   keyboardOK=write(address,2,0x1f);if(enter||digitalRead(15)!=LOW)break;delay(1);
  }
  if(!enter&&keyboardOK&&digitalRead(15)!=LOW){
   if(SystemSettings::chargeLimit80()){
    bool cable=false;const bool known=stableCable(cable);
    SleepStats::observe(known&&cable);BatteryService::readAndUpdate(known,cable);
   }
   const bool keyWake=esp_sleep_enable_ext0_wakeup(GPIO_NUM_15,0)==ESP_OK;
   const bool timerWake=!SystemSettings::chargeLimit80()||esp_sleep_enable_timer_wakeup(20000000ULL)==ESP_OK;
   if(keyWake&&timerWake){Serial.flush();esp_deep_sleep_start();}
  }
                                                                              
                                                               
  if(!enter)Serial.println("Wake filter: keyboard/wake configuration unavailable; restoring full input.");
 }
 if(owned){Wire.begin(8,9,100000);Wire.setTimeOut(30);SleepStats::finish(batterySample());}
 sleepOwned=false;sleepGPIO=false;sleepMagic=0;
 gpio_deep_sleep_hold_dis();gpio_hold_dis(GPIO_NUM_5);gpio_hold_dis(GPIO_NUM_6);gpio_hold_dis(GPIO_NUM_16);rtc_gpio_deinit(GPIO_NUM_15);
 if(cause==ESP_SLEEP_WAKEUP_EXT0)Serial.println("Wake: Enter SW21; keyboard backend restored during normal initialization.");
}

void begin(uint16_t bright,uint16_t dim){
 fg=bright;bg=dim;phase=Phase::Release;quiet=false;previewAt=millis();
 S3Board::cancelMenuHaptic();BoardDiagnostics::command("diag stop");
 SleepScreen::begin();
 if(oledOK){display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(0,0);display.println("DEEP SLEEP");display.println("Release ENTER / ESC cancels");display.println("WAKE: ENTER SW21");presentOLED();}
}
void cancel(){SleepScreen::end();if(phase==Phase::Armed)Keypad.begin();esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);phase=Phase::Off;}
bool active(){return phase!=Phase::Off;}bool armed(){return phase==Phase::Armed;}
void poll(){
 if(phase==Phase::Off||phase==Phase::Failed)return;
 uint32_t now=millis();
 if(phase==Phase::Release){
  SleepScreen::draw(uint32_t(now-previewAt));
  if(Keypad.isSwitchPressed(21)){quiet=false;return;}
  if(!quiet){quiet=true;releasedAt=now;return;}if(uint32_t(now-releasedAt)<200||uint32_t(now-previewAt)<SleepRaster::DURATION)return;
  if(!Keypad.prepareEnterWake()){fail("TCA full-matrix wake check failed");return;}
  phase=Phase::Armed;armedAt=now;return;
 }
 if(uint32_t(now-armedAt)<60)return;
 if(digitalRead(15)==LOW){fail("Keyboard INT remains LOW; retry");return;}
 esp_err_t result=esp_sleep_enable_ext0_wakeup(GPIO_NUM_15,0);
 if(result!=ESP_OK){fail("RTC wake configuration failed");return;}
                                                                                   
 bool host=S3Board::diagnosticUSBHost(false),amp=S3Board::diagnosticAmp(false),motor=S3Board::diagnosticVibration(false);
 if(!host||!amp||!motor){fail("Peripheral OFF readback failed");return;}
 WiFi.mode(WIFI_OFF);if(sdCardOK){SD.end();sdCardOK=false;}
 if(displaysReady()){
  if(oledOK){const uint8_t off=0xae;S3Board::oledWrite(oledAddress,0,&off,1);}
  tft.writecommand(0x28);tft.writecommand(0x10);
 }
 S3Board::setScreenEnabled(false);S3Board::applyDisplayPower(false);gpio_hold_en(GPIO_NUM_16);
 StatusLED::sleepOff();
 bool boostOff=S3Board::setBoostAwake(false);
 Serial.println(boostOff?"Sleep: boost OFF confirmed; charging configuration preserved.":"Sleep: boost OFF unconfirmed.");
                                                                     
                                                                                       
 for(int pin:{4,11,12,13,18,19,20,21,38,39,40,41,42})pinMode(pin,INPUT);
 digitalWrite(5,LOW);pinMode(5,OUTPUT);gpio_hold_en(GPIO_NUM_5);
 digitalWrite(6,HIGH);pinMode(6,OUTPUT);gpio_hold_en(GPIO_NUM_6);
 gpio_deep_sleep_hold_en();rtc_gpio_pullup_en(GPIO_NUM_15);rtc_gpio_pulldown_dis(GPIO_NUM_15);
 Serial.println("DEEP SLEEP: peripheral3V3 OFF, host/amp/motor OFF, LEDs black. Visible wake ENTER SW21 via TCA INT GPIO15; selected keyboard backend preserved.");Serial.flush();
 BatteryService::readAndUpdate(S3Board::usbCableKnown(),S3Board::usbCableDetected());
 SleepStats::start(batterySample());
 sleepOwned=true;sleepGPIO=Keypad.gpioRecovery();sleepMagic=0x534c5032;
 if(SystemSettings::chargeLimit80()){
  if(esp_sleep_enable_timer_wakeup(20000000ULL)!=ESP_OK){
                                                                                  
   Serial.println("Sleep: timer unavailable; return to normal boot.");sleepOwned=false;ESP.restart();return;
  }
 }
 esp_deep_sleep_start();
}
}
#endif
