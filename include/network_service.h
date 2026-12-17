#pragma once
#include <Arduino.h>
namespace NetworkService {
struct Entry {char ssid[33]={};int16_t rssi=-127;bool open=false;};
struct State {bool enabled=false,connected=false,joining=false,scanning=false,saved=false,saveOK=true,bleActive=false,apActive=false;uint8_t apClients=0;int16_t rssi=-127;uint8_t bars=0,count=0;uint32_t revision=0;char ssid[33]={},savedSSID[33]={},ip[16]={},message[64]={};};
#if CONFIG_IDF_TARGET_ESP32S3
void begin();void poll();const State& state();const Entry* entry(unsigned index);
void setDirectRadio(bool value);
void setAPStatus(bool active,uint8_t clients=0);void setAPLease(bool active);void setBusy(bool busy);
bool requestTimeSync();bool scan();bool connect(const char* ssid,const char* password,bool open=false,bool keepSavedPassword=false);
bool connectSaved();bool disconnect();bool forget();
void pcHeartbeat(bool present=true);bool pcConnected();
#else
inline void begin(){}inline void poll(){}inline const State& state(){static State s;return s;}inline const Entry* entry(unsigned){return nullptr;}
inline void setAPStatus(bool,uint8_t=0){}inline void setAPLease(bool){}inline void setBusy(bool){}inline bool requestTimeSync(){return false;}inline bool scan(){return false;}inline bool connect(const char*,const char*,bool=false,bool=false){return false;}
inline bool connectSaved(){return false;}inline bool disconnect(){return false;}inline bool forget(){return false;}inline void pcHeartbeat(bool=true){}inline bool pcConnected(){return false;}
#endif
}
