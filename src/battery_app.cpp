#include "battery_app.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "hardware.h"
#include "s3_board.h"
#include "battery_service.h"
#include "system_settings.h"
#include "sleep_stats.h"
#include "battery_rate.h"
#include "network_service.h"
#include "status_led.h"
#include "display_transfer.h"
#include <stdarg.h>
namespace BatteryApp {
namespace {
TFT_eSprite canvas(&tft);bool running=false,buffered=false,dirty=true,saveError=false;
uint8_t page=0;uint16_t fg=0xfe60,dim=0x9300;uint32_t last=0,revision=0,settingsRevision=0;
const char* const tabs[]={"STATUS","STATS","CAPACITY","SLEEP","RATE"};
template<class G>void text(G& g,int x,int y,uint16_t c,const char* s,uint8_t size=1){g.setTextFont(1);g.setTextSize(size);g.setTextColor(c,0);g.setCursor(x,y);g.print(s);}
template<class G>void format(G& g,int x,int y,uint16_t c,const char* f,...){char b[54];va_list a;va_start(a,f);vsnprintf(b,sizeof(b),f,a);va_end(a);text(g,x,y,c,b);}
template<class G>void render(G& g,uint16_t light,uint16_t muted,uint16_t green,uint16_t card){
 g.fillRect(0,0,318,187,0);g.setTextWrap(false,false);
 for(unsigned i=0;i<5;++i){int x=i*63;g.drawRoundRect(x,1,61,22,5,i==page?light:muted);text(g,x+3,8,i==page?light:muted,tabs[i]);}
 const auto& p=S3Board::power();const auto& c=BatteryService::control();const auto& s=BatteryService::statistics();const bool valid=p.state==S3Board::BatteryState::Valid;
 if(page==0){
  char b[20];if(valid)snprintf(b,sizeof(b),"%u%%",p.percent);else strcpy(b,"--%");text(g,12,34,light,b,4);
  g.drawRoundRect(139,36,103,35,5,green);g.fillRect(242,46,5,14,green);if(valid&&p.percent)g.fillRect(143,40,95*p.percent/100,27,green);
  if(valid)format(g,12,77,muted,"%u.%03u V   ~%u mAh left",p.millivolts/1000,p.millivolts%1000,unsigned(uint32_t(p.socQ8)*BatteryService::RATED_MAH/25600));else text(g,12,77,muted,"Battery reading unavailable");
  const char* state=!c.profileConfirmed?"Charge profile NOT confirmed":!c.storageOK?"Storage error / control guarded":!c.confirmed?"Charger control NOT confirmed":c.reconnect?"CHARGE LOCKED / reconnect USB":!c.cableKnown?"Checking USB connection":!c.cable?"ON BATTERY / USB disconnected":c.held?"CHARGE PAUSED / checking battery":p.charging&&!p.full?"USB CONNECTED / charging":p.full?"USB CONNECTED / battery full":"USB CONNECTED / charge enabled";
  text(g,12,89,muted,"1C target / BAT CC / code 1.45A*");
  text(g,12,101,c.reconnect?green:light,state);
  g.fillRoundRect(6,114,306,66,9,card);g.drawRoundRect(6,114,306,66,9,SystemSettings::chargeLimit80()?green:muted);
  g.drawRoundRect(17,130,27,27,5,SystemSettings::chargeLimit80()?green:muted);
  if(SystemSettings::chargeLimit80()){g.drawLine(22,143,29,150,green);g.drawLine(29,150,39,135,green);g.drawLine(22,144,29,151,green);g.drawLine(29,151,39,136,green);}
  text(g,55,124,light,"SAVE BATTERY",2);g.fillRoundRect(258,123,43,20,5,SystemSettings::chargeLimit80()?green:muted);char cap[8];if(SystemSettings::chargeCeiling())snprintf(cap,sizeof(cap),"%u%%",SystemSettings::chargeCeiling());else strcpy(cap,"FULL");text(g,263,130,0,cap);
  text(g,55,148,muted,SystemSettings::chargeLimit80()?"Limit reached: reconnect to restart":"Full charge / hardware termination");
  text(g,55,165,saveError?light:muted,saveError?"Could not save / try ENTER again":"ENTER:75/80/90/FULL  ESC: back");
 }else if(page==1){
  text(g,12,34,light,"CHARGING SESSIONS");format(g,12,56,light,"Charges started       %lu",(unsigned long)s.charges);
  format(g,12,74,muted,"USB connections       %lu",(unsigned long)s.connections);format(g,12,92,muted,"Ceiling stops         %lu",(unsigned long)s.limitStops);
  g.drawLine(12,108,303,108,muted);
  if(s.lastValid){format(g,12,119,light,"%s %.1f%% -> %.1f%%",s.active?"Current":"Last",s.lastStart/256.,s.lastPeak/256.);if(s.durationKnown)format(g,12,137,muted,"Observed time  %lluh %02um %02us",(unsigned long long)(s.lastSeconds/3600),unsigned(s.lastSeconds/60%60),unsigned(s.lastSeconds%60));else text(g,12,137,muted,"Time unknown / power interrupted");}else text(g,12,119,muted,"No charging session recorded yet");
  text(g,12,158,muted,"Since this update / not full wear cycles");text(g,12,174,muted,"One count per observed USB connection");
 }else if(page==2){
  text(g,12,34,light,"BATTERY HEALTH & CAPACITY");text(g,12,57,muted,"State of health:    Not measured");text(g,12,75,muted,"Actual full mAh:     Not measured");
  format(g,12,99,light,"Rated capacity:     %u mAh",BatteryService::RATED_MAH);
  if(valid){format(g,12,119,light,"Est. remaining:     ~%u mAh",unsigned(uint32_t(p.socQ8)*BatteryService::RATED_MAH/25600));format(g,12,137,muted,"Nominal energy:     ~%.2f Wh",p.socQ8/25600.*5.55);}else text(g,12,119,muted,"Est. remaining:     Unavailable");
  text(g,12,158,muted,"Estimate = modeled SOC x label capacity");text(g,12,174,muted,"*Current code, not measured battery A");
 }else if(page==3){
  const auto& r=SleepStats::last();text(g,12,34,light,"LAST DEEP SLEEP");
  if(!r.valid){text(g,12,64,muted,"No completed sleep measurement yet");return;}
  format(g,12,57,light,"Time: %lluh %02um %02us",(unsigned long long)(r.seconds/3600),unsigned(r.seconds/60%60),unsigned(r.seconds%60));
  if(r.batteryValid){format(g,12,79,muted,"SOC: %.2f%% -> %.2f%%",r.startSOC/256.,r.endSOC/256.);format(g,12,99,muted,"Used: %+.2f percentage points",(int(r.startSOC)-int(r.endSOC))/256.);format(g,12,119,muted,"Voltage: %u -> %u mV",r.startMV,r.endMV);}else text(g,12,79,muted,"Battery measurement unavailable");
  if(r.estimateValid)format(g,12,141,light,"Est. sleep left: %llud %02u:%02u:%02u",(unsigned long long)(r.remaining/86400),unsigned(r.remaining/3600%24),unsigned(r.remaining/60%60),unsigned(r.remaining%60));else text(g,12,141,muted,r.external?"USB observed / no discharge estimate":"Estimate needs >=30min / >=0.5% loss");
  text(g,12,174,muted,"RTC / gauge estimate, not a current test");
 }else{
  text(g,12,34,light,"LIVE BATTERY DISCHARGE");
  const bool cableKnown=S3Board::usbCableKnown(),usb=S3Board::usbCableDetected();
  const auto e=BatteryRate::calculate(valid,p.rateValid,p.rateRaw,p.socQ8,cableKnown,usb,p.charging);
  if(e.rateValid&&e.dischargePerHour>=0)format(g,12,58,light,"Approx. drain: %.2f %% / hour",e.dischargePerHour);
  else text(g,12,58,muted,usb?"USB connected / battery ETA unavailable":!valid||!p.rateValid?"Battery rate unavailable":"Waiting for discharge estimate");
  if(e.timeValid)format(g,12,82,light,"Approx. left: %luh %02lum",(unsigned long)(e.seconds/3600),(unsigned long)(e.seconds/60%60));
  else text(g,12,82,muted,"Approx. left: -- / model settling");
  format(g,12,105,muted,"TFT3.3V: %s  5V boost: %s",S3Board::screenOffByButton()?"OFF":"ON",SystemSettings::peripheral5VEnabled()&&!SystemSettings::energySaving()?"ON":"OFF requested");
  text(g,12,124,muted,NetworkService::state().connected?"Wi-Fi: connected":"Wi-Fi: not connected");
  format(g,12,145,muted,"Amplifier: %s  LEDs: %s",S3Board::amplifierEnabled()?"ON":"OFF",StatusLED::illuminated()?"ACTIVE":"OFF");
  text(g,12,166,muted,"SOC estimate / no per-device current");
 }
}
}
void begin(uint16_t bright,uint16_t muted){close();fg=bright;dim=muted;page=0;running=dirty=true;saveError=false;canvas.setColorDepth(4);buffered=canvas.createSprite(318,187)!=nullptr;if(buffered){canvas.setPaletteColor(0,0);canvas.setPaletteColor(1,fg);canvas.setPaletteColor(2,dim);canvas.setPaletteColor(3,0x07e0);canvas.setPaletteColor(4,0x10c2);}}
void showRate(){page=4;dirty=true;}
void close(){if(buffered)canvas.deleteSprite();buffered=false;running=false;}
void invalidate(){dirty=true;}
void draw(){if(!running||!displaysReady())return;if(buffered){canvas.resetViewport();render(canvas,1,2,3,4);DisplayTransfer::push(canvas,1,29,0,0,318,187);}else{tft.setViewport(1,29,318,187);render(tft,fg,dim,0x07e0,0x10c2);tft.resetViewport();}dirty=false;last=millis();revision=BatteryService::control().revision;settingsRevision=SystemSettings::revision();}
void poll(bool visible){if(!running||!visible)return;if(dirty||revision!=BatteryService::control().revision||settingsRevision!=SystemSettings::revision()||((page==1||page==4)&&uint32_t(millis()-last)>=1000))draw();}
bool handle(KeyCode key){if(key==KEY_ESC)return true;if(key==KEY_S||key==KEY_Z)page=(page+4)%5;else if(key==KEY_X||key==KEY_C||key==KEY_TAB)page=(page+1)%5;else if(key==KEY_ENTER&&page==0){uint8_t cap=SystemSettings::chargeCeiling();saveError=!SystemSettings::setChargeCeiling(cap==0?75:cap==75?80:cap==80?90:0);}dirty=true;return false;}
}
#endif
