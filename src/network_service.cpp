#include "network_service.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "system_settings.h"
#include <WiFi.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <esp_bt.h>
#include <stddef.h>
#include <string.h>
#include <ctype.h>
#include <esp_sntp.h>
#if defined(STERN_GBA_DYNAREC)
                                                                          
#define sntp_stop esp_sntp_stop
#endif
#include <sys/time.h>
#include "clock_service.h"
namespace NetworkService {
namespace {
struct Credentials {uint32_t magic;uint8_t version;char ssid[33],password[65];uint32_t checksum;};
volatile bool timeArrived=false;bool ntpStarted=false;
State current;Entry entries[20];Credentials saved{},pending{};
bool directRadio=false;
bool started=false,ap=false,busy=false,preparing=false,remember=false,temporaryScan=false,pcSeen=false;
uint32_t prepareAt=0,joinAt=0,retryAt=0,scanAt=0,lastPoll=0,pcAt=0,settingsRevision=UINT32_MAX;
uint32_t hash(const Credentials& c){uint32_t h=2166136261u;auto p=reinterpret_cast<const uint8_t*>(&c);for(size_t i=0;i<offsetof(Credentials,checksum);++i)h=(h^p[i])*16777619u;return h;}
void changed(const char* message){if(message)strlcpy(current.message,message,sizeof(current.message));++current.revision;}
bool validCredentials(const Credentials& c){size_t n=strnlen(c.ssid,sizeof(c.ssid)),p=strnlen(c.password,sizeof(c.password));if(!n||n>32||p>64)return false;if(p==64){for(size_t i=0;i<p;++i)if(!isxdigit(static_cast<unsigned char>(c.password[i])))return false;}return !p||p>=8;}
void cancelScan(){if(current.scanning){esp_wifi_scan_stop();WiFi.scanDelete();current.scanning=false;temporaryScan=false;}}
void mode(){const bool sta=SystemSettings::get().wifiEnabled||current.joining||preparing||current.scanning;WiFi.mode(ap?(sta?WIFI_AP_STA:WIFI_AP):(sta?WIFI_STA:WIFI_OFF));}
bool persist(const Credentials& c){Preferences p;bool ok=false;if(p.begin("bpc-wifi",false)){ok=p.putBytes("profile2",&c,sizeof(c))==sizeof(c);p.end();}if(ok){saved=c;current.saved=validCredentials(c);strlcpy(current.savedSSID,c.ssid,sizeof(current.savedSSID));}current.saveOK=ok;return ok;}
void prepare(const Credentials& c,bool save){cancelScan();pending=c;remember=save;current.saveOK=false;preparing=true;current.joining=true;prepareAt=millis();current.connected=false;mode();WiFi.persistent(false);WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);changed("Preparing connection...");}
}
void begin(){
 if(started)return;started=true;Preferences p;Credentials c{};
 if(p.begin("bpc-wifi",true)){
  const size_t length=p.getBytesLength("profile2");bool ok=false;
  if(length==sizeof(c)&&p.getBytes("profile2",&c,sizeof(c))==sizeof(c)&&c.magic==0x57494632&&c.version==2&&c.checksum==hash(c))ok=validCredentials(c);
  else if(length==0){c={};String name=p.getString("ssid",""),password=p.getString("pass","");strlcpy(c.ssid,name.c_str(),sizeof(c.ssid));strlcpy(c.password,password.c_str(),sizeof(c.password));c.magic=0x57494632;c.version=2;c.checksum=hash(c);ok=validCredentials(c);}p.end();
  if(ok){saved=c;current.saved=validCredentials(c);strlcpy(current.savedSSID,c.ssid,sizeof(current.savedSSID));}
 }
 retryAt=millis()-30000u;changed("Wi-Fi station OFF");
}
const State& state(){begin();return current;}
const Entry* entry(unsigned i){return i<current.count?&entries[i]:nullptr;}
void setBusy(bool value){busy=value;}
void setDirectRadio(bool value) {
 if(directRadio==value)return;
 begin();directRadio=value;
 if(value){
  cancelScan();current.connected=current.joining=preparing=false;
  changed("ESP-NOW messenger");
 }else{
  settingsRevision=UINT32_MAX;
  retryAt=millis()-30000u;
  if(SystemSettings::get().wifiEnabled&&current.saved)connectSaved();
 }
}
void setAPStatus(bool active,uint8_t clients){begin();clients=active?clients:0;if(current.apActive!=active||current.apClients!=clients){current.apActive=active;current.apClients=clients;++current.revision;}}
void setAPLease(bool value){begin();ap=value;if(!value){setAPStatus(false);mode();}}
void pcHeartbeat(bool present){pcSeen=present;pcAt=millis();}
bool pcConnected(){return pcSeen&&uint32_t(millis()-pcAt)<6500;}
bool connect(const char* ssid,const char* password,bool open,bool keep){
 begin();if(busy){changed("File transfer busy; try again shortly");return false;}Credentials c{};c.magic=0x57494632;c.version=2;
 if(!ssid||strlen(ssid)>32||!password||strlen(password)>64){changed("Check network name and password");return false;}
 strlcpy(c.ssid,ssid,sizeof(c.ssid));strlcpy(c.password,password,sizeof(c.password));
 if(!open&&!c.password[0]&&keep&&current.saved&&!strcmp(c.ssid,saved.ssid))strlcpy(c.password,saved.password,sizeof(c.password));
 if((open&&c.password[0])||(!open&&!c.password[0])||!validCredentials(c)){changed("Use 8-63 password bytes, or select Open network");return false;}
 c.checksum=hash(c);if(!SystemSettings::setWiFiEnabled(true)){changed("Cannot save Wi-Fi preference");return false;}
 prepare(c,true);return true;
}
bool connectSaved(){begin();if(busy||!current.saved){changed(busy?"File transfer busy":"No saved network");return false;}if(!SystemSettings::setWiFiEnabled(true)){changed("Cannot save Wi-Fi preference");return false;}prepare(saved,false);return true;}
bool disconnect(){begin();if(!SystemSettings::setWiFiEnabled(false)){changed("Cannot save Wi-Fi preference");return false;}cancelScan();preparing=current.joining=false;WiFi.disconnect(false,false);mode();current.connected=false;changed("Wi-Fi station OFF");return true;}
bool forget(){
 begin();if(busy){changed("File transfer busy");return false;}Credentials empty{};empty.magic=0x57494632;empty.version=2;empty.checksum=hash(empty);if(!persist(empty)){changed("Could not remove saved network");return false;}
                                                                             
 Preferences p;if(p.begin("bpc-wifi",false)){p.remove("ssid");p.remove("pass");p.end();}saved={};current.saved=false;current.savedSSID[0]=0;remember=false;preparing=current.joining=false;
 memset(&pending,0,sizeof(pending));WiFi.disconnect(false,false);mode();changed("Saved network removed");return true;
}
bool scan(){
 begin();if(busy||current.joining){changed("Connection/transfer busy; retry scan");return false;}if(current.scanning)return true;
 WiFi.scanDelete();temporaryScan=!SystemSettings::get().wifiEnabled;current.scanning=true;mode();
 int n=WiFi.scanNetworks(true,false);if(n==WIFI_SCAN_FAILED){current.scanning=false;mode();changed("Scan failed; try Refresh");return false;}
 scanAt=millis();current.count=0;changed("Scanning networks...");return true;
}
bool requestTimeSync(){if(WiFi.status()!=WL_CONNECTED){changed("Connect to a router first");return false;}if(ntpStarted)sntp_stop();sntp_setoperatingmode(SNTP_OPMODE_POLL);sntp_setservername(0,(char*)"pool.ntp.org");sntp_set_time_sync_notification_cb([](timeval*){timeArrived=true;});sntp_init();ntpStarted=true;changed("Network time requested");return true;}
void poll(){
 if(directRadio)return;
 begin();uint32_t now=millis();if(uint32_t(now-lastPoll)<100)return;lastPoll=now;
 if(timeArrived){timeArrived=false;timeval tv;gettimeofday(&tv,nullptr);ClockService::sync(uint64_t(tv.tv_sec)*1000+tv.tv_usec/1000,ClockService::offsetMinutes(),ClockService::zone());changed("Network time synchronized");}
 current.bleActive=esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_ENABLED;
 const bool enabled=SystemSettings::get().wifiEnabled;
 if(settingsRevision!=SystemSettings::revision()){
  settingsRevision=SystemSettings::revision();current.enabled=enabled;
  if(!enabled&&!temporaryScan){preparing=current.joining=false;WiFi.disconnect(false,false);mode();changed("Wi-Fi station OFF");}
 }
 if(current.scanning){int n=WiFi.scanComplete();if(n>=0){
   current.count=0;for(int i=0;i<n&&current.count<20;++i){String name=WiFi.SSID(i);if(!name.length())continue;bool duplicate=false;for(unsigned j=0;j<current.count;++j)duplicate|=name==entries[j].ssid;if(duplicate)continue;
    Entry& e=entries[current.count++];strlcpy(e.ssid,name.c_str(),sizeof(e.ssid));e.rssi=WiFi.RSSI(i);e.open=WiFi.encryptionType(i)==WIFI_AUTH_OPEN;}
   WiFi.scanDelete();current.scanning=temporaryScan=false;mode();changed(current.count?"Scan complete":"No networks found; use manual SSID");
  }else if(n==WIFI_SCAN_FAILED||uint32_t(now-scanAt)>20000){cancelScan();mode();changed("Scan failed; try Refresh or manual SSID");}
 }
 if(preparing&&!busy&&uint32_t(now-prepareAt)>=250){
  if(WiFi.status()==WL_CONNECTED){
   if(uint32_t(now-prepareAt)>2500){preparing=current.joining=false;remember=false;memset(&pending,0,sizeof(pending));retryAt=now;changed("Disconnect did not settle; try Connect again");}
  }else{
   mode();WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);const auto result=WiFi.begin(pending.ssid,pending.password);preparing=false;joinAt=now;
   if(result==WL_CONNECT_FAILED){current.joining=false;remember=false;memset(&pending,0,sizeof(pending));retryAt=now;changed("Router connection could not start; try again");}
   else changed("Connecting to router...");
  }
 }
 const bool hasIP=WiFi.localIP()!=IPAddress(0,0,0,0);
 const bool connected=WiFi.status()==WL_CONNECTED&&hasIP&&!preparing&&(!current.joining||WiFi.SSID()==pending.ssid);
 if(current.joining&&!preparing){
  if(connected){current.joining=false;current.connected=true;strlcpy(current.ssid,WiFi.SSID().c_str(),sizeof(current.ssid));
   bool ok=!remember||persist(pending);current.saveOK=ok;changed(ok?(remember?"Connected and saved":"Connected to saved network"):"Connected; credential save FAILED");remember=false;memset(&pending,0,sizeof(pending));retryAt=now;requestTimeSync();
  }else if(uint32_t(now-joinAt)>25000){WiFi.disconnect(false,false);current.joining=false;preparing=false;remember=false;memset(&pending,0,sizeof(pending));retryAt=now;requestTimeSync();changed("Connection failed: check router/password");}
 }
 if(current.connected!=connected){current.connected=connected;if(!connected){retryAt=now;changed(enabled?"Router disconnected":"Wi-Fi station OFF");}else changed("Connected to router");}
 if(connected){int16_t rssi=WiFi.RSSI();uint8_t bars=rssi>=-55?4:rssi>=-67?3:rssi>=-78?2:1;if(rssi!=current.rssi){current.rssi=rssi;++current.revision;}current.bars=bars;strlcpy(current.ssid,WiFi.SSID().c_str(),sizeof(current.ssid));strlcpy(current.ip,WiFi.localIP().toString().c_str(),sizeof(current.ip));}
 else {current.rssi=-127;current.bars=0;current.ip[0]=current.ssid[0]=0;}
 if(enabled&&current.saved&&!current.connected&&!current.joining&&!current.scanning&&!busy&&uint32_t(now-retryAt)>=30000)prepare(saved,false);
}
}
#endif
