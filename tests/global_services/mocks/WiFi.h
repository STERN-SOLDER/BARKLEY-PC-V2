#pragma once
#include "Arduino.h"
enum {WIFI_OFF,WIFI_STA,WIFI_AP,WIFI_AP_STA,WL_IDLE_STATUS,WL_CONNECTED,WL_CONNECT_FAILED,WIFI_ALL_CHANNEL_SCAN,WIFI_AUTH_OPEN,WIFI_AUTH_WPA2_PSK};
constexpr int WIFI_SCAN_RUNNING=-1,WIFI_SCAN_FAILED=-2;
struct IPAddress{bool valid=false;IPAddress(){}IPAddress(int a,int b,int c,int d){valid=a||b||c||d;}bool operator!=(const IPAddress& o){return valid!=o.valid;}String toString(){return valid?"192.168.1.25":"0.0.0.0";}};
struct WifiMock{
 bool validIP=true,delayDisconnect=false;int beginResult=WL_IDLE_STATUS;int currentMode=WIFI_OFF,link=WL_IDLE_STATUS,scanResult=-1,scanStart=-1,begins=0,disconnections=0;String ssid,password;std::vector<String> names;std::vector<int> strengths,auth;
 bool mode(int m){currentMode=m;return true;}void persistent(bool){}void setAutoReconnect(bool){}
 void disconnect(bool eraseAP,bool eraseNVS){assert(!eraseAP&&!eraseNVS);++disconnections;if(!delayDisconnect)link=WL_IDLE_STATUS;}
 int begin(const char* n,const char* p){assert(currentMode==WIFI_STA||currentMode==WIFI_AP_STA);ssid=n;password=p;++begins;return beginResult;}void setScanMethod(int n){assert(n==WIFI_ALL_CHANNEL_SCAN);}
 int status(){return link;}String SSID(){return ssid;}String SSID(int i){return names.at(i);}int RSSI(){return -60;}int RSSI(int i){return strengths.at(i);}int encryptionType(int i){return auth.at(i);}
 IPAddress localIP(){return validIP?IPAddress(192,168,1,25):IPAddress(0,0,0,0);}
 int scanNetworks(bool async,bool hidden){assert(async&&!hidden);return scanStart;}int scanComplete(){return scanResult;}void scanDelete(){}
};inline WifiMock WiFi;
