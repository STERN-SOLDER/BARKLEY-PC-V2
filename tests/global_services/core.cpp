#include "Preferences.h"
#include "WiFi.h"
#include "system_settings.h"
#include "network_service.h"
#include "json_string.h"
namespace S3Board{unsigned stops=0;void cancelMenuHaptic(){++stops;}bool diagnosticVibration(bool){return true;}bool diagnosticAmp(bool){return true;}bool diagnosticUSBHost(bool){return true;}bool setBoostAwake(bool){return true;}}
#include "../../src/system_settings.cpp"
#include "../../src/network_service.cpp"
namespace ClockService{unsigned syncs=0;bool sync(uint64_t,int,const char*){++syncs;return true;}int offsetMinutes(){return 0;}const char* zone(){return "UTC";}}
void resetSettings(){SystemSettings::loaded=false;SystemSettings::changed=0;SystemSettings::begin();}
void tick(uint32_t n=300){nowMs+=n;NetworkService::poll();}
void resetNetwork(){using namespace NetworkService;current={};saved={};pending={};started=ap=busy=preparing=remember=temporaryScan=pcSeen=false;settingsRevision=UINT32_MAX;begin();}
int main(){
 values["stern-shell/theme"]=3;values["stern-shell/menusize"]=2;values["stern-shell/splash"]=0;values["bpc-system/haptics"]=0;values["bpc-system/charge80"]=1;
 resetSettings();auto c=SystemSettings::get();assert(c.theme==3&&c.menuSize==2&&!c.splash&&!c.haptics&&c.chargeCeiling==80&&writes==0);
 c.haptics=1;c.wifiEnabled=1;c.energySaving=1;c.idleLED=4;c.encoderReversed=1;c.chargeCeiling=90;assert(SystemSettings::apply(c)&&writes==1&&!SystemSettings::hapticsEnabled()&&SystemSettings::hapticsPreferred());
 resetSettings();assert(SystemSettings::get().chargeCeiling==90&&SystemSettings::encoderReversed()&&SystemSettings::get().idleLED==4);assert(SystemSettings::apply(c)&&writes==1);
 nvsFail=true;c.theme=4;assert(!SystemSettings::apply(c)&&SystemSettings::get().theme==3);nvsFail=false;c.chargeCeiling=78;assert(!SystemSettings::apply(c));c=SystemSettings::get();c.energySaving=0;assert(SystemSettings::apply(c)&&SystemSettings::hapticsEnabled());
                                                                                            
 assert(SystemSettings::setHapticLevel(5)&&SystemSettings::setLEDLevel(1));resetSettings();assert(SystemSettings::hapticLevel()==5&&SystemSettings::get().ledLevel==1);
 assert(!SystemSettings::setHapticLevel(0)&&!SystemSettings::setLEDLevel(6));
                                                                        
                                                                                      
 {const auto before=SystemSettings::get();const unsigned priorStops=S3Board::stops;
  assert(SystemSettings::setTheme(5)&&SystemSettings::setHapticLevel(3)&&SystemSettings::setLEDLevel(2)&&SystemSettings::setButtonHapticsEnabled(false));
  assert(S3Board::stops==priorStops);
  assert(SystemSettings::setHapticsEnabled(false)&&S3Board::stops==priorStops+1);
  assert(SystemSettings::setHapticsEnabled(true)&&S3Board::stops==priorStops+1);
  assert(SystemSettings::setEnergySaving(true)&&S3Board::stops==priorStops+2);
  assert(SystemSettings::apply(before));}
 {SystemSettings::LegacyRecord old{};old.magic=0x53544632;old.version=2;old.config={4,2,1,1,1,75,3,0,1};uint32_t h=2166136261u;auto* raw=(uint8_t*)&old;for(size_t i=0;i<offsetof(SystemSettings::LegacyRecord,checksum);++i)h=(h^raw[i])*16777619u;old.checksum=h;blobs["bpc-system/configv2"]={raw,raw+sizeof(old)};resetSettings();assert(SystemSettings::get().theme==4&&SystemSettings::chargeCeiling()==75&&SystemSettings::hapticLevel()==2&&SystemSettings::get().ledLevel==3);assert(SystemSettings::setTheme(3));}
 {SystemSettings::Version3Record old{};old.magic=0x53544632;old.version=3;old.config={8,2,0,1,1,90,4,0,1,5,1};uint32_t h=2166136261u;auto* raw=(uint8_t*)&old;for(size_t i=0;i<offsetof(SystemSettings::Version3Record,checksum);++i)h=(h^raw[i])*16777619u;old.checksum=h;blobs["bpc-system/configv2"]={raw,raw+sizeof(old)};resetSettings();auto migrated=SystemSettings::get();assert(migrated.theme==8&&migrated.hapticLevel==5&&migrated.ledLevel==1&&migrated.buttonHaptics&&migrated.chargeCeiling==90);assert(SystemSettings::setButtonHapticsEnabled(false));resetSettings();assert(!SystemSettings::buttonHapticsEnabled()&&SystemSettings::hapticsEnabled());assert(SystemSettings::setButtonHapticsEnabled(true));auto bad=SystemSettings::get();bad.buttonHaptics=2;assert(!SystemSettings::apply(bad));}
                                                                             
 blobs["bpc-system/configv2"][0]^=1;resetSettings();assert(SystemSettings::get().theme==3&&SystemSettings::chargeCeiling()==80&&!SystemSettings::get().wifiEnabled);
 assert(SystemSettings::setWiFiEnabled(true));
 strings["bpc-wifi/ssid"]="old-router";strings["bpc-wifi/pass"]="oldpassword";resetNetwork();assert(NetworkService::state().saved);
 NetworkService::setAPLease(true);assert(!NetworkService::state().apActive);NetworkService::setAPStatus(true);assert(NetworkService::state().apActive&&!NetworkService::state().apClients);NetworkService::setAPStatus(true,1);assert(NetworkService::state().apClients==1);tick();assert(NetworkService::state().joining&&WiFi.currentMode==WIFI_AP_STA);tick();assert(WiFi.ssid=="old-router");WiFi.link=WL_CONNECTED;tick();assert(NetworkService::state().connected&&NetworkService::state().bars==3);
 assert(!NetworkService::connect("new","bad",false,false));assert(!NetworkService::connect("new","",false,true));
 NetworkService::setBusy(true);assert(!NetworkService::scan()&&!NetworkService::connectSaved());NetworkService::setBusy(false);
 assert(NetworkService::connect("hidden-router","password8",false));tick();assert(WiFi.ssid=="hidden-router");tick(26000);assert(!NetworkService::state().joining&&NetworkService::state().saved&&String(NetworkService::state().savedSSID)=="old-router");
 assert(NetworkService::connect("hidden-router","password8",false));tick();WiFi.link=WL_CONNECTED;tick();assert(NetworkService::state().saveOK&&String(NetworkService::state().savedSSID)=="hidden-router");
 resetNetwork();NetworkService::setAPLease(true);assert(NetworkService::state().saved);assert(NetworkService::connect("hidden-router","",false,true));tick();assert(WiFi.password=="password8");WiFi.link=WL_CONNECTED;nvsFail=true;tick();assert(!NetworkService::state().saveOK&&NetworkService::state().connected);nvsFail=false;
                                                                               
 WiFi.delayDisconnect=true;auto before=blobs["bpc-wifi/profile2"];assert(NetworkService::connect("hidden-router","anotherpass",false));tick(3000);assert(!NetworkService::state().joining&&!NetworkService::state().saveOK&&blobs["bpc-wifi/profile2"]==before);WiFi.delayDisconnect=false;
 assert(NetworkService::connect("hidden-router","anotherpass",false));tick();WiFi.link=WL_CONNECTED;WiFi.validIP=false;tick();assert(NetworkService::state().joining&&blobs["bpc-wifi/profile2"]==before);WiFi.validIP=true;tick();assert(!NetworkService::state().joining&&NetworkService::state().saveOK);
 WiFi.beginResult=WL_CONNECT_FAILED;assert(NetworkService::connect("failed","password8",false));tick();assert(!NetworkService::state().joining&&String(NetworkService::state().savedSSID)=="hidden-router");WiFi.beginResult=WL_IDLE_STATUS;
 assert(NetworkService::disconnect()&&WiFi.currentMode==WIFI_AP&&!NetworkService::state().connected);tick();assert(!NetworkService::state().enabled);
 assert(NetworkService::scan()&&WiFi.currentMode==WIFI_AP_STA);WiFi.names={"",u8"Дом","same","same"};WiFi.strengths={-80,-70,-40,-55};WiFi.auth={7,7,WIFI_AUTH_OPEN,7};WiFi.scanResult=4;tick();assert(NetworkService::state().count==2&&String(NetworkService::entry(0)->ssid)==u8"Дом"&&NetworkService::entry(1)->open&&WiFi.currentMode==WIFI_AP);
 assert(NetworkService::scan());WiFi.scanResult=-1;tick(21000);assert(!NetworkService::state().scanning&&WiFi.currentMode==WIFI_AP);
 nvsFail=true;assert(!NetworkService::forget()&&NetworkService::state().saved);nvsFail=false;assert(NetworkService::forget());
 strings["bpc-wifi/ssid"]="stale";strings["bpc-wifi/pass"]="stale-password";resetNetwork();assert(!NetworkService::state().saved);                                      
 NetworkService::setAPLease(false);assert(!NetworkService::state().apActive&&!NetworkService::state().apClients);
 assert(NetworkService::connect("open-network","",true));tick();WiFi.link=WL_CONNECTED;tick();assert(NetworkService::state().saved&&WiFi.password.empty());
 bleStatus=ESP_BT_CONTROLLER_STATUS_ENABLED;tick();assert(NetworkService::state().bleActive);NetworkService::pcHeartbeat();assert(NetworkService::pcConnected());tick(6501);assert(!NetworkService::pcConnected());NetworkService::pcHeartbeat();NetworkService::pcHeartbeat(false);assert(!NetworkService::pcConnected());
 auto quoted=JSONString::quote(String(u8"Дом \"wifi\"\n"));assert(quoted==String(u8"\"Дом \\\"wifi\\\"\\u000a\""));assert(JSONString::quote(String("\xff"))=="\"\\ufffd\"");
 puts("PASS actual global settings + network: atomic migration/reboot/corruption/write failure, all preference validation, effective energy overrides, saved/manual/open Wi-Fi, failed retry preserves credentials, AP survives STA-off/scan, tombstone forget, UTF-8 JSON, BLE and expiring UART PC proof");
}
