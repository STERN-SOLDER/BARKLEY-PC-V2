#include <Arduino.h>
#include "system_settings.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include <Preferences.h>
#include "s3_board.h"
#include <stddef.h>
#include <string.h>
namespace SystemSettings {
namespace {
struct LegacyConfig {uint8_t theme,menuSize,splash,haptics,encoderReversed,chargeCeiling,idleLED,energySaving,wifiEnabled;};
struct LegacyRecord {uint32_t magic;uint16_t version;LegacyConfig config;uint32_t checksum;};
struct Version3Config {uint8_t theme,menuSize,splash,haptics,encoderReversed,chargeCeiling,idleLED,energySaving,wifiEnabled,hapticLevel,ledLevel;};
struct Version3Record {uint32_t magic;uint16_t version;Version3Config config;uint32_t checksum;};
struct Record {uint32_t magic;uint16_t version;Config config;uint32_t checksum;};
static_assert(sizeof(Record)==sizeof(Version3Record),"Version3 migration header layout");
bool loaded=false;Config saved;uint32_t changed=0;bool peripheral5V=true;
bool applicationScope=false;Config applicationView,local;

uint32_t hash(const Record& r){uint32_t h=2166136261u;auto p=reinterpret_cast<const uint8_t*>(&r);for(size_t i=0;i<offsetof(Record,checksum);++i)h=(h^p[i])*16777619u;return h;}
bool equal(const Config& a,const Config& b){return a.theme==b.theme&&a.menuSize==b.menuSize&&a.splash==b.splash&&a.haptics==b.haptics&&a.buttonHaptics==b.buttonHaptics&&a.encoderReversed==b.encoderReversed&&a.chargeCeiling==b.chargeCeiling&&a.idleLED==b.idleLED&&a.energySaving==b.energySaving&&a.wifiEnabled==b.wifiEnabled&&a.hapticLevel==b.hapticLevel&&a.ledLevel==b.ledLevel;}
}
void begin(){
 if(loaded)return;Config legacy;Preferences p;
 if(p.begin("stern-shell",true)){legacy.theme=p.getUChar("theme",0);legacy.menuSize=p.getUChar("menusize",1);legacy.splash=p.getBool("splash",true);p.end();}
 if(legacy.theme>=THEME_COUNT)legacy.theme=0;if(legacy.menuSize<1||legacy.menuSize>2)legacy.menuSize=1;
 saved=legacy;Record r{};
 if(p.begin("bpc-system",true)){
  peripheral5V=p.getUChar("periph5v",1)!=0;
  saved.haptics=p.getUChar("haptics",1)!=0;saved.chargeCeiling=p.getUChar("charge80",0)?80:0;
  const size_t n=p.getBytesLength("configv2");
  if(n==sizeof(r)&&p.getBytes("configv2",&r,sizeof(r))==sizeof(r)&&r.magic==0x53544632&&r.version==4&&r.checksum==hash(r)&&valid(r.config))saved=r.config;
  else if(n==sizeof(Version3Record)&&r.magic==0x53544632&&r.version==3){
   Version3Record old{};if(p.getBytes("configv2",&old,sizeof(old))==sizeof(old)){
    uint32_t h=2166136261u;auto data=reinterpret_cast<const uint8_t*>(&old);for(size_t i=0;i<offsetof(Version3Record,checksum);++i)h=(h^data[i])*16777619u;
    if(old.checksum==h){Config migrated;memcpy(&migrated,&old.config,sizeof(old.config));if(valid(migrated))saved=migrated;}
   }
  }
  else if(n==sizeof(LegacyRecord)){
   LegacyRecord old{};if(p.getBytes("configv2",&old,sizeof(old))==sizeof(old)){
    uint32_t h=2166136261u;auto data=(const uint8_t*)&old;for(size_t i=0;i<offsetof(LegacyRecord,checksum);++i)h=(h^data[i])*16777619u;
    if(old.magic==0x53544632&&old.version==2&&old.checksum==h){Config migrated;memcpy(&migrated,&old.config,sizeof(old.config));if(valid(migrated))saved=migrated;}
   }
  }
  p.end();
 }
 loaded=true;
}
void useApplicationSettings(const char* ns){
 begin();applicationScope=false;if(!ns||!*ns)return;
                                                                                
                                                                                 
 local=Config{};local.splash=0;local.ledLevel=5;Preferences p;
 if(p.begin(ns,true)){
  local.menuSize=p.getUChar("sys_menu_size",1);local.idleLED=p.getUChar("sys_led",0);
  local.ledLevel=p.getUChar("sys_led_level",5);local.wifiEnabled=p.getUChar("sys_wifi",0);p.end();
 }
 if(local.menuSize<1||local.menuSize>2)local.menuSize=1;
 if(local.idleLED>=LED_COUNT)local.idleLED=0;
 if(local.ledLevel<1||local.ledLevel>5)local.ledLevel=5;
 if(local.wifiEnabled>1)local.wifiEnabled=0;
 applicationScope=true;
}
const Config& get(){
 begin();if(!applicationScope)return saved;
 applicationView=saved;applicationView.menuSize=local.menuSize;
 applicationView.splash=local.splash;applicationView.idleLED=local.idleLED;
 applicationView.ledLevel=local.ledLevel;applicationView.wifiEnabled=local.wifiEnabled;
 return applicationView;
}
bool apply(const Config& c){
 begin();if(!valid(c))return false;if(equal(c,saved))return true;
 Record r{};r.magic=0x53544632;r.version=4;r.config=c;r.checksum=hash(r);Preferences p;
 if(!p.begin("bpc-system",false))return false;bool ok=p.putBytes("configv2",&r,sizeof(r))==sizeof(r);p.end();
 if(!ok)return false;saved=c;++changed;
                                                                              
                                                                              
 if(!hapticsEnabled()){S3Board::cancelMenuHaptic();S3Board::diagnosticVibration(false);}return true;
}
bool hapticsPreferred(){return get().haptics;}bool hapticsEnabled(){return get().haptics&&!get().energySaving&&peripheral5VEnabled();}
bool buttonHapticsEnabled(){return hapticsEnabled()&&get().buttonHaptics;}
bool setButtonHapticsEnabled(bool on){begin();Config c=saved;c.buttonHaptics=on;return apply(c);}
bool setLEDLevel(uint8_t v){begin();Config c=saved;c.ledLevel=v;return apply(c);}
uint8_t hapticLevel(){return get().hapticLevel;}bool setHapticLevel(uint8_t n){begin();Config c=saved;c.hapticLevel=n;return apply(c);}
bool setHapticsEnabled(bool on){begin();Config c=saved;c.haptics=on;return apply(c);}
uint8_t chargeCeiling(){return get().chargeCeiling;}bool setChargeCeiling(uint8_t p){begin();Config c=saved;c.chargeCeiling=p;return apply(c);}
bool chargeLimit80(){return chargeCeiling()!=0;}bool setChargeLimit80(bool on){return setChargeCeiling(on?80:0);}
bool encoderReversed(){return get().encoderReversed;}bool setEncoderReversed(bool on){begin();Config c=saved;c.encoderReversed=on;return apply(c);}
bool peripheral5VEnabled(){begin();return peripheral5V;}
bool setPeripheral5VEnabled(bool on){
 begin();if(on==peripheral5V)return true;Preferences p;
 if(!p.begin("bpc-system",false))return false;const bool ok=p.putUChar("periph5v",on?1:0)==1;p.end();
 if(!ok)return false;peripheral5V=on;++changed;
 if(!on){S3Board::cancelMenuHaptic();S3Board::diagnosticVibration(false);S3Board::diagnosticAmp(false);S3Board::diagnosticUSBHost(false);S3Board::setBoostAwake(false);}
 return true;
}
bool energySaving(){return get().energySaving;}bool setEnergySaving(bool on){begin();Config c=saved;c.energySaving=on;return apply(c);}
bool setTheme(uint8_t v){begin();Config c=saved;c.theme=v;return apply(c);}bool setMenuSize(uint8_t v){begin();Config c=saved;c.menuSize=v;return apply(c);}bool setSplash(bool on){begin();Config c=saved;c.splash=on;return apply(c);}
bool setIdleLED(uint8_t v){begin();Config c=saved;c.idleLED=v;return apply(c);}bool setWiFiEnabled(bool on){begin();Config c=saved;c.wifiEnabled=on;return apply(c);}
uint32_t revision(){begin();return changed;}
const char* idleName(uint8_t id){static const char* n[]={"Cyan breathing","Warm gold breathing","Red breathing","Violet breathing","Rainbow flow"};return n[id<LED_COUNT?id:0];}
}
#else
namespace SystemSettings {const char* idleName(uint8_t){return "Unavailable";}}
#endif
