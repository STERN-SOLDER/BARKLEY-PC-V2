#include "json_string.h"
#include "file_path.h"
#include "target_config.h"
#include "transfer.h"
#include "hardware.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#include "wifi_transfer_screen.h"
#include "keypad.h"
#include "matrix_probe.h"
#include "sleep_service.h"
#endif
#include "clock_service.h"
#include "sd_apps.h"
#include "sd_store.h"
#include "io_workspace.h"
#include "app_removal.h"
#include "file_removal.h"
#include "converter_assets.h"
#include "web_page.h"
#include <WiFi.h>
#include "system_settings.h"
#include "network_service.h"
#include "ui_theme.h"
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <esp_sntp.h>
#include <bootloader_random.h>
#include <qrcode.h>
#include <mbedtls/sha256.h>
#include <new>
#include "shell_sounds.h"
#include "shared_audio.h"

namespace Transfer {
namespace {
WebServer* http=nullptr; DNSServer* dns=nullptr;
bool running=false, urlQR=false, storageReady=false, ntpStarted=false;
volatile bool timeArrived=false;
uint32_t activity=0, stationStarted=0; bool joining=false;
uint16_t colour=0xfe60;
char ssid[16]={}, password[17]={}, token[33]={};
String networkState="Not connected";
File uploadFile;
bool uploadOK=false; int uploadParts=0;
bool progressStream=false,uploadFeedback=false;
uint8_t sentPercent=255,storePass=0;uint32_t storePrevious=0;
void streamProgress(const char* stage,bool final=false);

uint32_t expectedSize=0, received=0;
String uploadError, targetPath, expectedHash;
bool appUpload=false, bmpUpload=false,musicUpload=false,genericUpload=false;
constexpr uint32_t MAX_FILE=512UL*1024*1024;
constexpr uint32_t MAX_MUSIC=32UL*1024*1024;
struct Client {char ip[16]={},name[33]={};uint32_t seen=0;bool used=false;} clients[2];
bool dashboard=false,qrPinned=false,panelFresh=true;
uint32_t lastPanel=0;int stations=-1;
enum class Phase {Idle,Receiving,Checking,Saved,Failed};Phase phase=Phase::Idle;
FileRemoval::Job removal;
String panelFile,panelClient;uint8_t panelPercent=0;
void drawPanel(bool force=false);
void observeStore(uint32_t done,uint32_t total);

mbedtls_sha256_context uploadHash;
bool hashing=false;
String quote(const String& in) {return JSONString::quote(in);}
void reply(int status,const String& message) {
    http->sendHeader("Cache-Control","no-store");
    http->send(status,"application/json",String("{\"ok\":")+(status<300?"true":"false")+",\"message\":"+quote(message)+"}");
}
void serveYield(){
#if CONFIG_IDF_TARGET_ESP32S3
 static uint32_t last=0;const uint32_t now=millis();if(uint32_t(now-last)>=10){last=now;S3Board::poll();}
#endif
 activity=millis();delay(0);
}
                                                                               
                                                                            
void converterAsset(const char* name,const char* mime){
 activity=millis();ConverterAssets::Asset asset;bool flash=ConverterAssets::find(name,asset);
 AppIO::Workspace block;if(!block){reply(503,"Not enough memory to serve converter.");return;}
 if(flash&&!ConverterAssets::verify(asset,block.data(),block.capacity(),serveYield)){reply(503,"Converter data failed verification. Reinstall the complete USB firmware package.");return;}
 File f;
 if(!flash){
  char path[96];snprintf(path,sizeof(path),"/web/converter/%s",name);if(sdCardOK)f=SD.open(path,FILE_READ);
  if(!f||f.isDirectory()){f.close();reply(503,"Converter data was not installed. Flash the complete USB firmware package; existing microSD files are preserved.");return;}
 }
 size_t remaining=flash?asset.bytes:f.size(),offset=0;
 http->sendHeader("Cache-Control","no-cache");
 if(flash)http->sendHeader("Content-Encoding","gzip");
 http->setContentLength(remaining);http->send(200,mime,"");
 auto client=http->client();
 while(remaining&&client.connected()){
  const size_t count=remaining<block.capacity()?remaining:block.capacity();
  if(flash?!ConverterAssets::read(asset,offset,block.data(),count):f.read(block.data(),count)!=count)break;
  size_t sent=0;while(sent<count&&client.connected()){size_t n=client.write(block.data()+sent,count-sent);if(!n)break;sent+=n;serveYield();}if(sent!=count)break;
  remaining-=count;offset+=count;serveYield();
 }
 f.close();if(remaining)client.stop();
}
bool authorized() { return http->header("X-BPC-Token")==token; }
bool requireAuth() { if(authorized())return true; reply(403,"Session expired. Reload the page."); return false; }
bool validHash(const String& s) { if(s.length()!=64)return false; for(size_t i=0;i<64;++i)if(!isxdigit(s[i]))return false; return true; }
bool decimal(const String& s,uint64_t& n) {
    if(!s.length()||s.length()>16)return false; n=0;
    for(size_t i=0;i<s.length();++i){if(s[i]<'0'||s[i]>'9')return false;n=n*10+s[i]-'0';}return true;
}
void clearUpload() {
    uploadFile.close(); if(hashing){mbedtls_sha256_free(&uploadHash);hashing=false;}
}
void transferFailedSound() {
 static bool reported=false;
 static uint32_t last=0;
 const uint32_t now=millis();
 if(reported&&uint32_t(now-last)<400)return;
 reported=true;last=now;
 ShellSounds::play(ShellSounds::Effect::Cancel);
}
void rejectUpload(const char* why) {
 uploadError=why;uploadOK=false;clearUpload();phase=Phase::Failed;drawPanel(true);
 if(uploadFeedback){transferFailedSound();uploadFeedback=false;}
}
void streamProgress(const char* stage,bool final){
 if(!progressStream||(!final&&sentPercent==panelPercent))return;
 sentPercent=panelPercent;
 String data="{\"percent\":"+String(panelPercent)+",\"stage\":"+quote(stage);
 if(final)data+=",\"ok\":"+String(uploadOK?"true":"false")+",\"message\":"+quote(uploadOK?String("Saved to ")+targetPath:uploadError);
 http->sendContent(data+"}\n");
}
void beginProgress(){
 if(http->header("X-BPC-Progress")!="1")return;
 progressStream=true;sentPercent=255;
 http->sendHeader("Cache-Control","no-store");
 http->setContentLength(CONTENT_LENGTH_UNKNOWN);
 http->send(200,"application/x-ndjson; charset=utf-8","");
 streamProgress("Verifying and saving on microSD");
}
void observeApp(const char*,uint8_t percent){
 panelPercent=max(panelPercent,uint8_t(90+uint32_t(percent)*3/100));
 streamProgress("Verifying application");drawPanel();
}

#if CONFIG_IDF_TARGET_ESP32S3
void themedTransfer(bool force=false){
 S3Board::poll();ShellSounds::poll();                                                                       
 WiFiTransferRaster::Model m;m.connected=dashboard;m.state=static_cast<WiFiTransferRaster::State>(phase);m.percent=panelPercent;m.time=millis();m.ssid=ssid;m.password=password;
 const auto& p=S3Board::power();m.battery=SystemBattery::Snapshot(p.state==S3Board::BatteryState::Valid,p.chargerValid,p.charging,p.full,p.percent);
 WiFiTransferScreen::draw(m,urlQR,force);panelFresh=false;
}
#endif
void drawBattery(bool force){
#if CONFIG_IDF_TARGET_ESP32S3
 themedTransfer(force);
#else
 (void)force;
#endif
}

void drawQR() {
#if CONFIG_IDF_TARGET_ESP32S3
    themedTransfer(true);
#else
    if(!displaysReady())return;
    tft.resetViewport();tft.fillScreen(TFT_BLACK);tft.setTextFont(1);tft.setTextSize(1);tft.setTextWrap(false);
    auto line=[](int y,const char* s,uint16_t c){tft.setTextColor(c,TFT_BLACK);tft.setCursor(10,y);tft.print(s);};
    line(28,urlQR?"2. OPEN WEB":"1. JOIN WIFI",colour);
    line(49,"NETWORK",0x8410);line(61,ssid,TFT_WHITE);
    line(82,"PASSWORD",0x8410);char half[9];memcpy(half,password,8);half[8]=0;line(94,half,TFT_WHITE);line(106,password+8,TFT_WHITE);
    line(129,"WEB ADDRESS",0x8410);line(141,"192.168.",TFT_WHITE);line(153,"4.1",TFT_WHITE);
    line(177,"ENTER:",colour);line(189,"switch QR",colour);line(208,"ESC: menu",colour);line(222,"MENU: term",colour);
    constexpr int QRX=114,QRY=25,QRSIDE=196;
    tft.fillRect(QRX,QRY,QRSIDE,QRSIDE,TFT_WHITE);
    char payload[100];
    if(urlQR)snprintf(payload,sizeof(payload),"http://192.168.4.1/");
    else snprintf(payload,sizeof(payload),"WIFI:T:WPA;S:%s;P:%s;;",ssid,password);
    uint8_t modules[400];QRCode qr;
    if(qrcode_initText(&qr,modules,4,ECC_MEDIUM,payload)!=0) {line(165,"QR error",TFT_RED);return;}
    const int scale=QRSIDE/(qr.size+8), side=(qr.size+8)*scale;
    const int x=QRX+(QRSIDE-side)/2+4*scale,y=QRY+(QRSIDE-side)/2+4*scale;
    for(uint8_t row=0;row<qr.size;++row)for(uint8_t col=0;col<qr.size;++col)
        if(qrcode_getModule(&qr,col,row))tft.fillRect(x+col*scale,y+row*scale,scale,scale,TFT_BLACK);
    drawBattery(true);
#endif
}

const char* directory(const String& kind){return kind=="app"?"/apps":kind=="image"?"/images":kind=="music"?"/music":nullptr;}
String clientName(const String& input) {
    String out;for(size_t i=0;i<input.length()&&out.length()<32;++i){const unsigned char c=input[i];if(c>=32&&c<127)out+=char(c);}
    return out.length()?out:String("Web client");
}
void rememberClient(const String& supplied) {
    const String ip=http->client().remoteIP().toString();int slot=0;
    for(int i=0;i<2;++i){if(clients[i].used&&ip==clients[i].ip){slot=i;break;}
        if(!clients[i].used||uint32_t(millis()-clients[i].seen)>uint32_t(millis()-clients[slot].seen))slot=i;}
    const String name=clientName(supplied);Client& c=clients[slot];
    const bool changed=!c.used||strcmp(c.name,name.c_str())||strcmp(c.ip,ip.c_str());
    strlcpy(c.ip,ip.c_str(),sizeof(c.ip));strlcpy(c.name,name.c_str(),sizeof(c.name));c.seen=millis();c.used=true;
    if(!qrPinned||phase==Phase::Receiving||phase==Phase::Checking)dashboard=true;
    if(changed)panelFresh=true;
}
void drawPanel(bool force) {
#if CONFIG_IDF_TARGET_ESP32S3
    if(dashboard)themedTransfer(force);
#else
    if(!displaysReady())return;
    if(!dashboard)return;
    if(!force&&!panelFresh&&uint32_t(millis()-lastPanel)<100)return;
    const bool labels=force||panelFresh;
    lastPanel=millis();tft.resetViewport();tft.setTextFont(1);tft.setTextSize(1);tft.setTextWrap(false);
    auto line=[](int x,int y,const char* value,uint16_t c){tft.setTextColor(c,TFT_BLACK);tft.setCursor(x,y);tft.print(value);};
    if(panelFresh){tft.fillScreen(TFT_BLACK);tft.drawRect(0,0,320,240,colour);
        line(12,24,"STERN OS / FILE TRANSFER",colour);tft.drawFastHLine(12,34,296,colour);
        line(12,221,"ENTER: QR codes   ESC: menu",colour);panelFresh=false;}
    char row[49];
    if(labels){tft.fillRect(12,40,296,94,TFT_BLACK);
    snprintf(row,sizeof(row),"Wi-Fi devices: %d",max(0,stations));line(12,40,row,0x8410);
    int y=55;bool named=false;for(const auto& c:clients)if(c.used){line(12,y,c.name,TFT_WHITE);y+=13;named=true;}
    if(!named)line(12,55,"Open 192.168.4.1 in your browser",TFT_WHITE);
    if(panelFile.length()){line(12,87,panelClient.c_str(),colour);line(12,105,panelFile.c_str(),TFT_WHITE);}
    }
    const char* title=phase==Phase::Receiving?"RECEIVING":phase==Phase::Checking?"VERIFYING SD":phase==Phase::Saved?"SAVED TO SD":phase==Phase::Failed?"TRANSFER FAILED":"READY TO RECEIVE";
    if(labels){tft.fillRect(12,140,296,67,TFT_BLACK);line(12,140,title,phase==Phase::Failed?TFT_RED:colour);}
    tft.fillRect(14,161,292,14,TFT_BLACK);tft.fillRect(12,187,296,9,TFT_BLACK);
    tft.drawRect(12,159,296,18,colour);int width=292*panelPercent/100;
    if(width)tft.fillRect(14,161,width,14,colour);
    if(phase==Phase::Checking){const int x=14+(millis()/70)%280;tft.fillRect(x,163,10,10,TFT_WHITE);}
    if(phase==Phase::Receiving||phase==Phase::Checking||phase==Phase::Saved){snprintf(row,sizeof(row),"%u%%  %lu / %lu KB",panelPercent,(unsigned long)(received/1024),(unsigned long)(expectedSize/1024));line(12,187,row,TFT_WHITE);}
    else if(phase==Phase::Failed){char msg[49];strlcpy(msg,uploadError.c_str(),sizeof(msg));line(12,187,msg,TFT_RED);}
    drawBattery(labels);
#endif
}

void observeStore(uint32_t done,uint32_t total){
 activity=millis();phase=Phase::Checking;
 if(total){
  if(storePrevious&&done<=storePrevious)storePass=1;
  storePrevious=done;
  const uint8_t base=appUpload?93:91;
  panelPercent=max(panelPercent,uint8_t(base+(uint64_t(storePass)*total+done)*(99-base)/(uint64_t(total)*2)));
 }
 streamProgress("Verifying and saving on microSD");drawPanel();
 ShellSounds::poll();
}
void draw(){
#if CONFIG_IDF_TARGET_ESP32S3
 WiFiTransferScreen::invalidate();
#endif
 if(dashboard){panelFresh=true;drawPanel(true);}else drawQR();}
void status() {
    activity=millis();char clock[12];ClockService::text(clock,sizeof(clock));
    String s="{\"ok\":true,\"version\":\"" BPC_SHELL_VERSION "\",\"token\":";s+=quote(token);
    s+=",\"chipId\":"+String(TargetConfig::CHIP_ID)+",\"appMaxSize\":"+String(TargetConfig::APP_SIZE);
    s+=",\"sd\":";s+=sdCardOK?"true":"false";s+=",\"storage\":";s+=storageReady?"true":"false";
    char calendar[12];ClockService::date(calendar,sizeof(calendar));
    s+=",\"clock\":"+quote(clock)+",\"zone\":"+quote(ClockService::zone())+",\"date\":"+quote(calendar);
#if CONFIG_IDF_TARGET_ESP32S3
    const auto& n=NetworkService::state();networkState=n.message;
    s+=",\"wifiConnected\":"+String(n.connected?"true":"false")+",\"wifiJoining\":"+String(n.joining?"true":"false")+",\"wifiSaved\":"+String(n.saved?"true":"false")+",\"wifiSaveOK\":"+String(n.saveOK?"true":"false")+",\"wifiSSID\":"+quote(n.ssid)+",\"savedSSID\":"+quote(n.savedSSID)+",\"rssi\":"+String(n.rssi)+",\"signalBars\":"+String(n.bars)+",\"bleActive\":"+String(n.bleActive?"true":"false");
#endif
    s+=",\"network\":"+quote(networkState)+",\"ip\":"+quote(WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():String(""));
    s+=",\"heap\":"+String(ESP.getFreeHeap())+"}";
    http->sendHeader("Cache-Control","no-store");http->send(200,"application/json",s);
}
#if CONFIG_IDF_TARGET_ESP32S3
String preferencesJSON(){
 const auto& c=SystemSettings::get();String j="{\"ok\":true,\"revision\":"+String(SystemSettings::revision());
 j+=",\"peripheral5V\":"+String(SystemSettings::peripheral5VEnabled()?"true":"false");
 const auto fx=ShellSounds::config();j+=",\"effectsEnabled\":"+String(fx.enabled)+",\"effectsVolume\":"+String(fx.volume)+",\"mediaVolume\":"+String(SharedAudio::volume());
 j+=",\"theme\":"+String(c.theme)+",\"menuSize\":"+String(c.menuSize)+",\"splash\":"+String(c.splash)+",\"haptics\":"+String(c.haptics)+",\"buttonHaptics\":"+String(c.buttonHaptics)+",\"hapticLevel\":"+String(c.hapticLevel)+",\"ledLevel\":"+String(c.ledLevel)+",\"encoderReversed\":"+String(c.encoderReversed)+",\"chargeCeiling\":"+String(c.chargeCeiling)+",\"idleLED\":"+String(c.idleLED)+",\"energySaving\":"+String(c.energySaving)+",\"wifiEnabled\":"+String(c.wifiEnabled)+",\"hallConfigurable\":false,\"hallRemoved\":true,\"hallEnabled\":false,\"lidOpen\":"+String(S3Board::physicalDisplaySupplyEnabled()?"true":"false")+",\"screenBlanked\":"+String(S3Board::screenOffByButton()?"true":"false")+",\"screenPowerControllable\":true,\"themes\":[";
 for(unsigned i=0;i<UITheme::COUNT;++i){if(i)j+=',';j+="{\"id\":"+String(i)+",\"name\":"+quote(UITheme::themes[i].name)+",\"color\":"+String(UITheme::themes[i].light)+",\"dim\":"+String(UITheme::themes[i].dim)+"}";}j+="],\"ledEffects\":[";
 for(unsigned i=0;i<SystemSettings::LED_COUNT;++i){if(i)j+=',';j+=quote(SystemSettings::idleName(i));}return j+"]}";
}
void preferenceRequest(){
 activity=millis();if(!requireAuth())return;
 if(http->method()==HTTP_POST){if(phase==Phase::Receiving||phase==Phase::Checking){reply(409,"Wait for the file transfer to finish.");return;}
  if(http->args()==1&&(http->argName(0)=="effectsEnabled"||http->argName(0)=="effectsVolume"||http->argName(0)=="mediaVolume")){
   uint64_t value=0;const String key=http->argName(0);
   if(!decimal(http->arg(0),value)||value>(key=="effectsEnabled"?1:100)){reply(400,"Invalid sound setting.");return;}
   auto fx=ShellSounds::config();if(key=="effectsEnabled")fx.enabled=value;else if(key=="effectsVolume")fx.volume=value;
   const bool ok=key=="mediaVolume"?SharedAudio::setVolume(value):ShellSounds::configure(fx);
   if(!ok){reply(500,"Could not save. Previous settings retained.");return;}
   http->sendHeader("Cache-Control","no-store");http->send(200,"application/json",preferencesJSON());return;
  }
  auto c=SystemSettings::get();bool found=false;
  for(int i=0;i<http->args();++i){String name=http->argName(i),value=http->arg(i);uint64_t number=0;if(!decimal(value,number)||number>255){reply(400,"Invalid setting value.");return;}
   uint8_t* field=nullptr;
   if(name=="theme")field=&c.theme;else if(name=="menuSize")field=&c.menuSize;else if(name=="splash")field=&c.splash;else if(name=="haptics")field=&c.haptics;else if(name=="buttonHaptics")field=&c.buttonHaptics;else if(name=="hapticLevel")field=&c.hapticLevel;else if(name=="ledLevel")field=&c.ledLevel;else if(name=="encoderReversed")field=&c.encoderReversed;else if(name=="chargeCeiling")field=&c.chargeCeiling;else if(name=="idleLED")field=&c.idleLED;else if(name=="energySaving")field=&c.energySaving;else if(name=="wifiEnabled")field=&c.wifiEnabled;
   if(!field){reply(400,"Unknown setting or hardware-only control.");return;}*field=number;found=true;
  }
  if(!found||!SystemSettings::valid(c)){reply(400,"Setting is outside its supported range.");return;}
  if(!SystemSettings::apply(c)){reply(500,"Could not save. Previous settings retained.");return;}
 }
 http->sendHeader("Cache-Control","no-store");http->send(200,"application/json",preferencesJSON());
}
void scanRequest(){
 activity=millis();if(!requireAuth())return;if(http->method()==HTTP_POST&&!NetworkService::scan()){reply(409,NetworkService::state().message);return;}
 const auto& n=NetworkService::state();String j="{\"ok\":true,\"scanning\":"+String(n.scanning?"true":"false")+",\"message\":"+quote(n.message)+",\"networks\":[";
 for(unsigned i=0;i<n.count;++i){if(i)j+=',';const auto* e=NetworkService::entry(i);j+="{\"ssid\":"+quote(e->ssid)+",\"rssi\":"+String(e->rssi)+",\"open\":"+String(e->open?"true":"false")+"}";}j+="]}";http->sendHeader("Cache-Control","no-store");http->send(200,"application/json",j);
}
String keyboardJSON(){
 String j="{\"ok\":true,\"mode\":";j+=quote(KeyboardBackend::value(Keypad.backendMode()));
 j+=",\"automatic\":"+String(Keypad.automaticDetection()?"true":"false");
 j+=",\"active\":"+quote(Keypad.gpioRecovery()?"gpio":"fifo")+",\"ready\":"+String(Keypad.ready()?"true":"false");
 j+=",\"verifying\":"+String(Keypad.detectingBackend()?"true":"false")+",\"status\":"+quote(Keypad.backendStatus());
 return j+",\"warning\":"+quote(KeyboardBackend::warning())+"}";
}
void keyboardRequest(){
 activity=millis();if(!requireAuth())return;
 if(http->method()==HTTP_POST){
  if(phase==Phase::Receiving||phase==Phase::Checking||MatrixProbe::active()||SleepService::active()){reply(409,"Finish the current transfer or test before switching keyboard mode.");return;}
  if(http->args()!=2||!http->hasArg("mode")||http->arg("confirm")!="1"){reply(400,"Confirm the keyboard warning before switching mode.");return;}
  const String value=http->arg("mode");
  if(value!="gpio"&&value!="fifo"&&value!="auto"){reply(400,"Choose gpio, fifo or auto.");return;}
  const auto mode=value=="auto"?KeyboardBackend::Mode::Automatic:value=="fifo"?KeyboardBackend::Mode::FIFO:KeyboardBackend::Mode::GPIO;
  if(!Keypad.setBackend(mode)){reply(500,"Could not save or start the keyboard mode. Reload status. PuTTY recovery: keypad gpio.");return;}
 }
 http->sendHeader("Cache-Control","no-store");http->send(200,"application/json",keyboardJSON());
}
#endif
String encoded(const String& value){const char* hex="0123456789ABCDEF";String out;for(size_t i=0;i<value.length();++i){uint8_t c=value[i];if(isalnum(c)&&c<128||c=='-'||c=='_'||c=='.')out+=char(c);else{out+='%';out+=hex[c>>4];out+=hex[c&15];}}return out;}
void genericFiles(){
 if(!requireAuth())return;if(!sdCardOK||!storageReady){reply(503,"microSD storage is unavailable.");return;}
 const String path=http->arg("path");uint64_t offset=0;
 if(!FilePath::valid(path.c_str())||(http->hasArg("offset")&&!decimal(http->arg("offset"),offset))||offset>1000000){reply(400,"Invalid folder path or offset.");return;}
 File dir=SD.open(path);if(!dir||!dir.isDirectory()){reply(404,"Folder not found.");return;}
 http->setContentLength(CONTENT_LENGTH_UNKNOWN);http->send(200,"application/json","{\"ok\":true,\"path\":"+quote(path)+",\"files\":[");
 unsigned index=0,count=0;bool more=false;
 for(File f=dir.openNextFile();f;f=dir.openNextFile()){
  String name=FilePath::basename(f.name());String full=(path=="/"?path:path+"/")+name;
  if(!FilePath::valid(full.c_str(),false)){f.close();continue;}
  if(index++<offset){f.close();continue;}if(count==128){more=true;f.close();break;}
  http->sendContent(String(count?",":"")+"{\"name\":"+quote(name)+",\"path\":"+quote(full)+",\"directory\":"+String(f.isDirectory()?"true":"false")+",\"size\":"+String(f.size())+"}");
  ++count;f.close();delay(0);
 }
 dir.close();http->sendContent("],\"next\":"+String(more?uint32_t(offset+count):0)+"}");http->sendContent("");
}
void genericDownload(){
 if(!authorized()&&http->arg("token")!=token){reply(403,"Reload the page before downloading.");return;}
 const String path=http->arg("path");if(!FilePath::valid(path.c_str(),false)){reply(400,"Invalid file path.");return;}
 File f=SD.open(path);if(!f||f.isDirectory()){reply(404,"File not found.");return;}
 http->sendHeader("Cache-Control","no-store");http->sendHeader("Content-Disposition",String("attachment; filename=\"download\"; filename*=UTF-8''")+encoded(FilePath::basename(path.c_str())));
 http->streamFile(f,"application/octet-stream");f.close();
}
void removeApplication(){
 activity=millis();if(!requireAuth())return;
 if(phase==Phase::Receiving||phase==Phase::Checking||removal.active()){reply(409,"Wait for the current operation to finish.");return;}
 if(!storageReady||!sdCardOK){reply(503,"microSD storage is unavailable.");return;}
 if(http->arg("confirm")!="1"||!AppRemoval::validID(http->arg("id").c_str())){reply(400,"Invalid application or missing confirmation.");return;}
 const auto result=AppRemoval::remove(SD,http->arg("id").c_str());
 if(result==AppRemoval::Result::Removed){SDApps::scan();reply(200,"Application BIN and SHA removed from microSD.");}
 else if(result==AppRemoval::Result::HashFailed){SDApps::scan();reply(500,"Application BIN removed; checksum cleanup failed. Retry Delete.");}
 else if(result==AppRemoval::Result::BinFailed)reply(500,"Could not remove application BIN. Both files retained.");
 else reply(400,"Application paths are not readable regular files. Nothing removed.");
}
void createFolder(){
 activity=millis();if(!requireAuth())return;if(phase==Phase::Receiving||phase==Phase::Checking||removal.active()){reply(409,"Wait for the current operation to finish.");return;}
 String path=http->arg("path");if(!storageReady||!sdCardOK){reply(503,"microSD storage is unavailable.");return;}
 if(!FilePath::valid(path.c_str(),false)){reply(400,"Invalid folder path.");return;}
 if(SD.exists(path)){reply(409,"This name already exists.");return;}
 String parent=path.substring(0,path.lastIndexOf('/'));if(!parent.length())parent="/";File dir=SD.open(parent);bool ok=dir&&dir.isDirectory();dir.close();
 if(!ok){reply(404,"Parent folder not found.");return;}ok=SD.mkdir(path.c_str());reply(ok?200:500,ok?"Folder created.":"Cannot create folder.");
}
String removalJSON(){
 return String("{\"ok\":true,\"id\":")+removal.id()+",\"state\":"+quote(removal.status())+",\"path\":"+quote(removal.target())+",\"files\":"+removal.files()+",\"folders\":"+removal.folders()+",\"message\":"+quote(removal.error())+"}";
}
void removeFileRequest(){
 activity=millis();if(!requireAuth())return;
 if(phase==Phase::Receiving||phase==Phase::Checking||removal.active()){reply(409,"Wait for the current operation to finish.");return;}
 if(!sdCardOK||!storageReady){reply(503,"microSD storage is unavailable.");return;}
 const String path=http->arg("path");
 if(http->arg("confirm")!="1"||!FilePath::valid(path.c_str(),false)){reply(400,"Invalid/protected path or missing confirmation.");return;}
 if(!removal.begin(SD,path.c_str())){reply(404,"Entry is not readable. Nothing removed.");return;}
 phase=Phase::Checking;panelFile=path;panelPercent=0;panelClient="File manager";drawPanel(true);
 http->sendHeader("Cache-Control","no-store");http->send(202,"application/json; charset=utf-8",removalJSON());
}
void removeFileStatus(){
 activity=millis();if(!requireAuth())return;uint64_t id=0;
 if(!decimal(http->arg("id"),id)||!id||id!=removal.id()){reply(404,"Deletion job not found.");return;}
 if(http->method()==HTTP_POST){
  if(http->arg("cancel")!="1"){reply(400,"Choose Cancel to stop deletion.");return;}
  removal.cancel();phase=Phase::Failed;panelFresh=true;
 }
 http->sendHeader("Cache-Control","no-store");http->send(200,"application/json; charset=utf-8",removalJSON());
}
void files() {
    activity=millis();const String kind=http->arg("kind");if(kind=="file"){genericFiles();return;}const bool apps=kind=="app",music=kind=="music";const char* dir=directory(kind);
    if(!dir){reply(400,"Invalid file kind.");return;}
    if(!sdCardOK){reply(503,"Insert a microSD card and reopen Wi-Fi transfer.");return;}
    File root=SD.open(dir);http->setContentLength(CONTENT_LENGTH_UNKNOWN);http->send(200,"application/json","{\"files\":[");
    bool first=true;unsigned count=0;
    if(root&&root.isDirectory())for(File f=root.openNextFile();f;f=root.openNextFile()) {
        String name=f.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
        String lower=name;lower.toLowerCase();
        if(!f.isDirectory()&&SDApps::safeName(name.c_str()) && (apps?lower.endsWith(".bin"):music?lower.endsWith(".mp3"):(lower.endsWith(".raw")||lower.endsWith(".bmp")))) {
            http->sendContent(String(first?"":",")+"{\"name\":"+quote(name)+",\"size\":"+String(f.size())+"}");first=false;
            if(++count>=128){f.close();break;}
        } f.close();delay(0);
    }
    http->sendContent("],\"limited\":"+String(count>=128?"true":"false")+"}");http->sendContent("");
}
void download() {
    activity=millis();const String name=http->arg("name"),kind=http->arg("kind");if(kind=="file"){genericDownload();return;}
    if(!SDApps::safeName(name.c_str())||!directory(kind)){reply(400,"Invalid file name.");return;}
    String lower=name;lower.toLowerCase();
    if(kind=="app"?!lower.endsWith(".bin"):kind=="music"?!lower.endsWith(".mp3"):(!lower.endsWith(".raw")&&!lower.endsWith(".bmp"))) {reply(400,"Unsupported file.");return;}
    File f=SD.open(String(directory(kind))+"/"+name);
    if(!f||f.isDirectory()){reply(404,"File not found.");return;}
    http->sendHeader("Content-Disposition",String("attachment; filename=\"")+name+"\"");http->streamFile(f,kind=="music"?"audio/mpeg":"application/octet-stream");f.close();
}
void upload() {
    HTTPUpload& u=http->upload();activity=millis();
    if(u.status==UPLOAD_FILE_START) {
        if(removal.active()){uploadOK=false;uploadError="Wait for folder deletion to finish.";return;}
        clearUpload();++uploadParts;uploadOK=false;received=0;progressStream=false;uploadFeedback=false;storePass=0;storePrevious=0;
        if(uploadParts!=1){rejectUpload("Send one file at a time.");return;}
        if(!authorized()){rejectUpload("Session expired. Reload the page.");return;}
        uploadFeedback=true;
        if(!sdCardOK||!storageReady){rejectUpload("SD is unavailable or a previous SD transaction needs recovery.");return;}
        const String kind=http->arg("kind"),name=http->arg("name");
        genericUpload=kind=="file";appUpload=kind=="app";musicUpload=kind=="music";bmpUpload=name.endsWith(".bmp");uint64_t size;
        expectedHash=http->header("X-Content-SHA256");expectedHash.toLowerCase();
        if((genericUpload?!FilePath::valid(http->arg("path").c_str(),false):(!directory(kind)||!SDApps::safeName(name.c_str())))||!validHash(expectedHash)||
           !decimal(http->header("X-File-Size"),size)||(!size&&!genericUpload)||size>(genericUpload?MAX_FILE:appUpload?TargetConfig::APP_SIZE:musicUpload?MAX_MUSIC:240000)) {rejectUpload("Invalid upload metadata or file size.");return;}
        if(!genericUpload&&(appUpload?!name.endsWith(".bin"):musicUpload?!name.endsWith(".mp3"):(!bmpUpload&&!name.endsWith(".raw")))) {rejectUpload("Choose a compatible BIN, MP3, RAW or BMP file.");return;}
        expectedSize=size;targetPath=genericUpload?http->arg("path"):String(directory(kind))+"/"+name;
        if(genericUpload){File old=SD.open(targetPath);bool folder=old&&old.isDirectory();old.close();if(folder||(SD.exists(targetPath)&&http->arg("replace")!="1")){rejectUpload("Name exists. Enable Replace existing files to overwrite.");return;}
         String parent=targetPath.substring(0,targetPath.lastIndexOf('/'));if(!parent.length())parent="/";File dir=SD.open(parent);bool ok=dir&&dir.isDirectory();dir.close();if(!ok){rejectUpload("Destination folder does not exist.");return;}}

        rememberClient(http->header("X-BPC-Client"));panelClient=clientName(http->header("X-BPC-Client"));panelFile=FilePath::basename(targetPath.c_str());
        dashboard=true;qrPinned=false;panelFresh=true;phase=Phase::Receiving;panelPercent=0;drawPanel(true);
        if(!SDStore::prepare()){storageReady=false;rejectUpload("Cannot prepare SD. Check the card.");return;}
        uploadFile=SD.open(SDStore::TEMP,FILE_WRITE);if(!uploadFile){rejectUpload("Cannot create a temporary SD file.");return;}
        mbedtls_sha256_init(&uploadHash);hashing=true;
        if(mbedtls_sha256_starts_ret(&uploadHash,0)){rejectUpload("Cannot start integrity check.");return;}
        uploadError="";uploadOK=true;
    } else if(u.status==UPLOAD_FILE_WRITE && uploadOK) {
        if(u.currentSize>expectedSize-received || uploadFile.write(u.buf,u.currentSize)!=u.currentSize ||
           mbedtls_sha256_update_ret(&uploadHash,u.buf,u.currentSize)){rejectUpload("Upload failed. Check free space on SD.");return;}
        received+=u.currentSize;panelPercent=expectedSize?uint64_t(received)*90/expectedSize:90;drawPanel();
    } else if(u.status==UPLOAD_FILE_END && uploadOK) {
        uploadFile.flush();uploadFile.close();uint8_t digest[32];char hex[65];
        if(received!=expectedSize||mbedtls_sha256_finish_ret(&uploadHash,digest)){rejectUpload("Incomplete file.");return;}
        mbedtls_sha256_free(&uploadHash);hashing=false;
        for(int i=0;i<32;++i)snprintf(hex+i*2,3,"%02x",digest[i]);
        if(expectedHash!=hex){rejectUpload("SHA256 mismatch. Please try again.");return;}
        phase=Phase::Checking;panelPercent=90;beginProgress();drawPanel(true);
        if(appUpload) {
            SDApps::App app;File f=SD.open(SDStore::TEMP);const bool ok=SDApps::inspect(f,app,true,nullptr,observeApp);f.close();
            if(!ok || targetPath!=String("/apps/")+app.id+".bin") {rejectUpload("Incompatible or damaged app. Shell updates use USB.");return;}
        } else if(musicUpload){if(!SDStore::musicValid(SDStore::TEMP)){rejectUpload("Not a supported MP3: MPEG Layer III required.");return;}}
        else if(!genericUpload&&!SDStore::imageValid(SDStore::TEMP,bmpUpload)){rejectUpload("Image must be RAW RGB565 or BMP24 at 320 x 240.");return;}
        if(progressStream&&!http->client().connected()){rejectUpload("Connection ended before SD commit.");return;}
        panelPercent=appUpload?93:91;streamProgress("Verifying and saving on microSD");
        const char* dir=appUpload?"/apps":musicUpload?"/music":"/images";
        if(!genericUpload&&!SD.exists(dir)&&!SD.mkdir(dir)){rejectUpload("Cannot create SD folder.");return;}
        if(!SDStore::publish(targetPath.c_str(),appUpload,hex,expectedSize,observeStore)){storageReady=SDStore::recover();rejectUpload("SD commit failed. Original file retained where recoverable.");return;}
        if(appUpload)SDApps::scan();rememberClient(http->header("X-BPC-Client"));phase=Phase::Saved;panelPercent=100;drawPanel(true);
        if(!http->client().connected())transferFailedSound();
        else if(http->header("X-BPC-Queue-Last")!="0")ShellSounds::play(ShellSounds::Effect::Success);
        uploadFeedback=false;
    } else if(u.status==UPLOAD_FILE_ABORTED) {rejectUpload("Upload cancelled.");uploadParts=0;}
}
void ntpCallback(timeval*) {timeArrived=true;}
void startNtp() {
    if(ntpStarted)sntp_stop();
    sntp_setoperatingmode(SNTP_OPMODE_POLL);sntp_setservername(0,(char*)"pool.ntp.org");
    sntp_set_time_sync_notification_cb(ntpCallback);sntp_init();ntpStarted=true;
}
}
bool begin(uint16_t accent) {
    if(running)return true;
    SystemUI::transferMode(true);
#if CONFIG_IDF_TARGET_ESP32S3
    WiFiTransferScreen::reset();
#endif
    colour=accent;urlQR=false;dashboard=qrPinned=false;panelFresh=true;phase=Phase::Idle;panelFile=panelClient="";stations=-1;for(auto& c:clients)c=Client{};uploadParts=0;uploadError="";networkState="Not connected";joining=false;timeArrived=false;
    storageReady=sdCardOK&&SDStore::prepare();
                                                                                  
    bootloader_random_enable();
    snprintf(ssid,sizeof(ssid),"STERN-%04X",unsigned(esp_random()&0xffff));
    const char* classes[]={"ABCDEFGHJKLMNPQRSTUVWXYZ","abcdefghjkmnpqrstuvwxyz","23456789","!@#%+-_=?."};
    const char* alphabet="ABCDEFGHJKLMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz23456789!@#%+-_=?.";
    for(int i=0;i<16;++i) {const char* chars=i<4?classes[i]:alphabet;password[i]=chars[esp_random()%strlen(chars)];}password[16]=0;
    for(int i=15;i>0;--i){const int j=esp_random()%(i+1);const char c=password[i];password[i]=password[j];password[j]=c;}
    for(int i=0;i<4;++i)snprintf(token+i*8,9,"%08lx",(unsigned long)esp_random());
    bootloader_random_disable();
    NetworkService::setAPLease(true);
    WiFi.persistent(false);
    if(!WiFi.mode(WIFI_STA)){SystemUI::transferMode(false);WiFi.mode(WIFI_OFF);NetworkService::setAPLease(false);return false;}
    wifi_config_t conf={};memcpy(conf.ap.ssid,ssid,strlen(ssid));conf.ap.ssid_len=strlen(ssid);
    memcpy(conf.ap.password,password,16);conf.ap.channel=1;conf.ap.authmode=WIFI_AUTH_WPA2_PSK;conf.ap.max_connection=2;
    if(esp_wifi_stop()!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK ||
       esp_wifi_set_config(WIFI_IF_AP,&conf)!=ESP_OK || esp_wifi_start()!=ESP_OK ||
       !WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0))) {
        SystemUI::transferMode(false);WiFi.mode(WIFI_OFF);NetworkService::setAPLease(false);return false;
    }
    http=new(std::nothrow)WebServer(80);dns=new(std::nothrow)DNSServer;
    if(!http||!dns){stop();return false;}
    const char* headers[]={"X-BPC-Token","X-Content-SHA256","X-File-Size","X-BPC-Client","X-BPC-Progress","X-BPC-Queue-Last"};http->collectHeaders(headers,6);
    http->on("/",HTTP_GET,[](){activity=millis();http->sendHeader("Content-Encoding","gzip");http->sendHeader("Cache-Control","no-store");http->send_P(200,"text/html; charset=utf-8",(const char*)WEB_PAGE,WEB_PAGE_SIZE);});
    http->on("/converter/ffmpeg.js",HTTP_GET,[](){converterAsset("ffmpeg.js","text/javascript; charset=utf-8");});
    http->on("/converter/814.ffmpeg.js",HTTP_GET,[](){converterAsset("814.ffmpeg.js","text/javascript; charset=utf-8");});
    http->on("/converter/ffmpeg-core.js",HTTP_GET,[](){converterAsset("ffmpeg-core.js","text/javascript; charset=utf-8");});
    http->on("/converter/ffmpeg-core.wasm",HTTP_GET,[](){converterAsset("ffmpeg-core.wasm","application/wasm");});
    http->on("/api/client",HTTP_POST,[](){activity=millis();if(!requireAuth())return;rememberClient(http->arg("name"));drawPanel(true);reply(200,"Client registered.");});
    http->on("/api/transfer/event",HTTP_POST,[](){
        activity=millis();if(!requireAuth())return;
        if(http->arg("event")!="cancel"&&http->arg("event")!="fail"){reply(400,"Unknown transfer event.");return;}
        transferFailedSound();reply(200,"Transfer ended.");
    });
    http->on("/api/mkdir",HTTP_POST,createFolder);
    http->on("/api/fs/remove",HTTP_POST,removeFileRequest);
    http->on("/api/fs/job",HTTP_GET,removeFileStatus);
    http->on("/api/fs/job",HTTP_POST,removeFileStatus);
    http->on("/api/apps/remove",HTTP_POST,removeApplication);
    http->on("/api/status",HTTP_GET,status);http->on("/api/files",HTTP_GET,files);http->on("/api/file",HTTP_GET,download);
    http->on("/api/upload",HTTP_POST,[](){
        if(progressStream){
            streamProgress(uploadOK?"Saved to microSD":"Transfer failed",true);http->sendContent("");
        }else if(!authorized())reply(403,"Session expired. Reload the page.");
        else reply(uploadOK&&uploadParts==1?200:400,uploadOK&&uploadParts==1?String("Saved to ")+targetPath:(uploadError.length()?uploadError:String("No file received.")));
        clearUpload();uploadParts=0;uploadOK=false;progressStream=false;uploadFeedback=false;
    },upload);
    http->on("/api/time",HTTP_POST,[](){
        activity=millis();if(!requireAuth())return;
        uint64_t ms;String offset=http->arg("offset"),zone=http->arg("zone");
        char* end=nullptr;const long mins=strtol(offset.c_str(),&end,10);
        if(!decimal(http->arg("unix_ms"),ms)||!offset.length()||!end||*end||zone.length()>39||!ClockService::sync(ms,mins,zone.c_str()))reply(400,"Invalid time.");
        else reply(200,"Clock synchronized.");
    });
#if CONFIG_IDF_TARGET_ESP32S3
    http->on("/api/preferences",HTTP_GET,preferenceRequest);http->on("/api/preferences",HTTP_POST,preferenceRequest);
    http->on("/api/keyboard",HTTP_GET,keyboardRequest);http->on("/api/keyboard",HTTP_POST,keyboardRequest);
    http->on("/api/scan",HTTP_GET,scanRequest);http->on("/api/scan",HTTP_POST,scanRequest);
    http->on("/api/network",HTTP_POST,[](){
     activity=millis();if(!requireAuth())return;if(phase==Phase::Receiving||phase==Phase::Checking){reply(409,"Wait for the file transfer to finish.");return;}
     String action=http->arg("action");bool ok=false;
     if(action=="forget")ok=NetworkService::forget();else if(action=="disconnect")ok=NetworkService::disconnect();else if(action=="saved")ok=NetworkService::connectSaved();
     else if(action=="connect")ok=NetworkService::connect(http->arg("ssid").c_str(),http->arg("password").c_str(),http->arg("open")=="1",true);
     else {reply(400,"Unknown network action.");return;}reply(ok?202:400,NetworkService::state().message);
    });
    http->on("/api/ntp",HTTP_POST,[](){activity=millis();if(!requireAuth())return;bool ok=NetworkService::requestTimeSync();reply(ok?202:409,NetworkService::state().message);});
#else
    http->on("/api/network",HTTP_POST,[](){
        activity=millis();if(!requireAuth())return;
        if(http->arg("action")=="forget") {Preferences p;if(p.begin("bpc-wifi",false)){p.clear();p.end();}WiFi.disconnect(false,false);joining=false;networkState="Not connected";reply(200,"Saved network removed.");return;}
        String name=http->arg("ssid"),pass=http->arg("password");
        Preferences p;if(!p.begin("bpc-wifi",false)){reply(500,"Cannot open settings.");return;}
        if(http->arg("action")=="saved") {name=p.getString("ssid","");pass=p.getString("pass","");}
        if(!name.length()||name.length()>32||pass.length()>63||(pass.length()&&pass.length()<8)){p.end();reply(400,"Check network name and password.");return;}
                                                                                           
        p.end();WiFi.mode(WIFI_AP_STA);WiFi.begin(name.c_str(),pass.c_str());
        joining=true;stationStarted=millis();networkState="Connecting";reply(200,"Connecting. Reconnect to the same STERN Wi-Fi if necessary.");
    });
    http->on("/api/ntp",HTTP_POST,[](){activity=millis();if(!requireAuth())return;if(WiFi.status()!=WL_CONNECTED)reply(409,"Connect to a router with Internet access first.");else{startNtp();reply(200,"Requesting network time.");}});
#endif
    http->onNotFound([](){
        if(http->uri().startsWith("/api/")){reply(404,"Unknown command.");return;}
        http->sendHeader("Location","http://192.168.4.1/");http->send(302,"text/plain","");
    });
#if CONFIG_IDF_TARGET_ESP32S3
    if(SystemSettings::get().wifiEnabled&&NetworkService::state().saved)NetworkService::connectSaved();
#endif
    dns->start(53,"*",IPAddress(192,168,4,1));http->begin();activity=millis();running=true;NetworkService::setAPStatus(true,0);draw();
    Serial.printf("Wi-Fi transfer: AP %s, heap %u, largest free block %u\n",ssid,ESP.getFreeHeap(),ESP.getMaxAllocHeap());
    return true;
}
void stop() {
    removal.cancel();
    NetworkService::setAPStatus(false);NetworkService::setBusy(false);
    clearUpload();if(http){http->stop();delete http;http=nullptr;}if(dns){dns->stop();delete dns;dns=nullptr;}
    if(ntpStarted){sntp_stop();ntpStarted=false;}
#if CONFIG_IDF_TARGET_ESP32S3
    WiFi.softAPdisconnect(true);NetworkService::setAPLease(false);
#else
    WiFi.disconnect(false,false);WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);
#endif
    SystemUI::transferMode(false);
    running=false;joining=false;memset(password,0,sizeof(password));memset(token,0,sizeof(token));
}
bool poll() {
    if(!running)return false;dns->processNextRequest();http->handleClient();ShellSounds::poll();
    if(removal.active()){
        removal.tick(SD);activity=millis();
        if(!removal.active()){
            phase=removal.state()==FileRemoval::State::Done?Phase::Saved:Phase::Failed;
            SDApps::scan();panelFresh=true;
        }
    }
    const int count=WiFi.softAPgetStationNum();NetworkService::setAPStatus(true,max(0,count));
    if(count!=stations){
      stations=count;panelFresh=true;
      if(count==0){dashboard=false;qrPinned=false;urlQR=false;for(auto& c:clients)c=Client{};
        if(phase==Phase::Receiving||phase==Phase::Checking)rejectUpload("Device disconnected.");
      }else if(!qrPinned)dashboard=true;
      draw();
    }
    for(auto& c:clients)if(c.used&&uint32_t(millis()-c.seen)>35000){c.used=false;panelFresh=true;}
    if(dashboard)drawPanel();else drawBattery(false);
#if CONFIG_IDF_TARGET_ESP32S3
    NetworkService::setBusy(phase==Phase::Receiving||phase==Phase::Checking||removal.active());NetworkService::poll();
#else
    if(joining) {
        if(WiFi.status()==WL_CONNECTED) {
            joining=false;networkState="Connected";
            Preferences p;if(p.begin("bpc-wifi",false)){p.putString("ssid",WiFi.SSID());p.putString("pass",WiFi.psk());p.end();}startNtp();
        }else if(uint32_t(millis()-stationStarted)>25000){WiFi.disconnect(false,false);joining=false;networkState="Connection failed";}
    }
#endif
    if(timeArrived){timeArrived=false;timeval tv;gettimeofday(&tv,nullptr);ClockService::sync(uint64_t(tv.tv_sec)*1000+tv.tv_usec/1000,ClockService::offsetMinutes(),ClockService::zone());}
    if(uint32_t(millis()-activity)>600000){stop();return false;}return true;
}
void toggleQR(){if(dashboard){dashboard=false;urlQR=false;qrPinned=true;}else if(!urlQR)urlQR=true;else{dashboard=stations>0;urlQR=false;qrPinned=false;}draw();}
void refreshDisplay(){if(running)draw();}
void setTheme(uint16_t accent){colour=accent;panelFresh=true;}
bool active(){return running;}
}
