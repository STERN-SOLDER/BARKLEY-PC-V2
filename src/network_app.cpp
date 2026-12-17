#include "network_app.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "hardware.h"
#include "keypad.h"
#include "network_service.h"
#include "system_settings.h"
#include "display_transfer.h"
#include "wheel_menu.h"
#include <string.h>
namespace NetworkApp {
namespace {
enum class Page {Root,Scan,SSID,Security,Password};Page page=Page::Root;
TFT_eSprite canvas(&tft);bool active=false,buffered=false,dirty=true,show=false;uint16_t fg=0xfe60,dim=0x9300;
ClassicList::State rootWheel,scanWheel;int& selected=rootWheel.cursor;int& network=scanWheel.cursor;uint32_t revision=0,last=0;char ssid[33]={},password[65]={},notice[60]={};
void note(const char* s){strlcpy(notice,s,sizeof(notice));dirty=true;}
void context(){if(editing()||page==Page::Security)WheelMenu::leave();if(page==Page::Root)rootWheel.reset(selected);if(page==Page::Scan)scanWheel.reset(network);Keypad.setInputContext(editing()?BPCInput::Context::Text:BPCInput::Context::Default);dirty=true;}
void root(){page=Page::Root;context();}
void join(bool open){if(NetworkService::connect(ssid,password,open,true)){root();note("Connecting; old network is kept on failure");}else note(NetworkService::state().message);}
template<class G>void text(G& g,int x,int y,const char* s,uint16_t c,uint8_t size=1){g.setTextFont(1);g.setTextSize(size);g.setTextColor(c,0);g.setCursor(x,y);g.print(s);}
template<class G>void render(G& g,uint16_t light,uint16_t muted,uint16_t green){
 g.fillRect(0,0,318,187,0);g.setTextWrap(false,false);const auto& s=NetworkService::state();
 text(g,10,3,"WI-FI CONNECTION",light,2);
 if(page==Page::Root){
  char line[51];snprintf(line,sizeof(line),"%s  %s",s.connected?"CONNECTED":s.joining?"CONNECTING":s.enabled?"NOT CONNECTED":"STATION OFF",s.connected?s.ip:"");text(g,10,27,line,s.connected?green:muted);
  snprintf(line,sizeof(line),"Saved: %.32s",s.saved?s.savedSSID:"none");text(g,10,41,line,muted);text(g,10,55,s.message,muted);
  const char* labels[]={SystemSettings::get().wifiEnabled?"Wi-Fi station: ON":"Wi-Fi station: OFF","Scan networks","Use saved network","Manual / hidden SSID","Forget saved network","Sync network time"};
  int first=selected>3?selected-3:0;for(int i=first;i<6&&i<first+5;++i){int y=75+(i-first)*18;g.fillRect(7,y,304,17,i==selected?light:0);text(g,12,y+5,labels[i],i==selected?0:light);}
 }else if(page==Page::Scan){
  text(g,10,28,s.scanning?"Scanning... ENTER refresh":"ENTER select / R refresh / ESC back",muted);
  if(!s.count)text(g,10,59,s.scanning?"Please wait":"No results; use Manual / hidden SSID",light);
  if(network>=s.count)network=s.count?int(s.count)-1:0;int first=network>3?network-3:0;
  for(int i=first;i<s.count&&i<first+7;++i){const auto* e=NetworkService::entry(i);char row[50];snprintf(row,sizeof(row),"%.29s %ddBm%s",e->ssid,e->rssi,e->open?" OPEN":"");int y=47+(i-first)*18;g.fillRect(7,y,304,17,i==network?light:0);text(g,11,y+5,row,i==network?0:light);}
 }else if(page==Page::Security){
  text(g,10,35,ssid,light);text(g,10,67,"Is this an OPEN network?",muted);text(g,10,93,"ENTER: secured / password",light);text(g,10,118,"SPACE: open / no password",light);text(g,10,147,"ESC: edit network name",muted);
 }else {
  text(g,10,31,page==Page::SSID?"NETWORK NAME / max32 bytes":"PASSWORD /8-63 bytes or64 hex",muted);text(g,10,48,page==Page::Password?ssid:"Use FN to select LETTERS /123",muted);
  const char* value=page==Page::SSID?ssid:password;char masked[65];size_t length=strlen(value);memset(masked,'*',length);masked[length]=0;const char* display=(page==Page::Password&&!show)?masked:value;if(length>45)display+=length-45;
  g.drawRoundRect(7,73,304,34,5,light);text(g,14,87,display,light);text(g,10,119,"ENTER continue / Backspace delete",muted);
  text(g,10,138,page==Page::Password?"TAB show/hide / blank keeps SAME saved SSID":"ESC back (LETTERS mode Q)",muted);
  char mode[48];snprintf(mode,sizeof(mode),"Mode:%s / FN changes / LETTERS Q=ESC",Keypad.inputModeName());text(g,10,157,mode,muted);
 }
 if(notice[0])text(g,10,176,notice,light);
}
}
void begin(uint16_t light,uint16_t muted){close();fg=light;dim=muted;active=dirty=true;page=Page::Root;selected=network=0;show=false;notice[0]=0;canvas.setColorDepth(4);buffered=canvas.createSprite(318,187)!=nullptr;if(buffered){canvas.setPaletteColor(0,0);canvas.setPaletteColor(1,fg);canvas.setPaletteColor(2,dim);canvas.setPaletteColor(3,0x07e0);}context();}
void close(){if(buffered)canvas.deleteSprite();buffered=false;active=false;memset(password,0,sizeof(password));}
void invalidate(){dirty=true;}bool editing(){return active&&(page==Page::SSID||page==Page::Password);}
void draw(){if(!active||!displaysReady())return;
 if(page==Page::Root||page==Page::Scan){const auto& state=NetworkService::state();
  const char* labels[]={SystemSettings::get().wifiEnabled?"Wi-Fi station ON":"Wi-Fi station OFF","Scan networks","Use saved network","Manual / hidden SSID","Forget saved network","Sync network time"};
  auto name=[&](int i){if(page==Page::Root)return labels[i];auto* e=NetworkService::entry(i);return e?e->ssid:"";};
  char meta[80];snprintf(meta,sizeof(meta),"%s / %s",state.connected?"CONNECTED":state.joining?"CONNECTING":"NOT CONNECTED",state.connected?state.ip:state.saved?state.savedSSID:"");
  WheelMenu::draw(page==Page::Root?rootWheel:scanWheel,page==Page::Root?6:state.count,name,fg,SystemSettings::get().menuSize,0,24,320,216,page==Page::Root?"WI-FI CONNECTION":"AVAILABLE NETWORKS","",notice[0]?notice:state.scanning?"SCANNING...":page==Page::Scan&&!state.count?"NO NETWORKS / R SCAN / ESC BACK":meta);
  dirty=false;revision=state.revision;last=millis();return;
 }if(buffered){canvas.resetViewport();render(canvas,1,2,3);DisplayTransfer::push(canvas,1,29,0,0,318,187);}else{tft.setViewport(1,29,318,187);render(tft,fg,dim,0x07e0);tft.resetViewport();}dirty=false;revision=NetworkService::state().revision;last=millis();}
void poll(bool visible){if(!active||!visible)return;if(uint32_t(millis()-last)>=30){auto& motion=page==Page::Root?rootWheel:scanWheel;bool moving=(page==Page::Root||page==Page::Scan)&&motion.moving();if(moving)motion.animate();if(dirty||moving||revision!=NetworkService::state().revision)draw();}}
bool input(const BPCInput::Event& e){
 if(!active||!e.pressed())return false;KeyCode k=BPCInput::legacyKey(e.key);
 if(k==KEY_ESC){if(page==Page::Root)return true;if(page==Page::Password){page=Page::Root;memset(password,0,sizeof(password));}else if(page==Page::Security)page=Page::SSID;else page=Page::Root;context();return false;}
 if(editing()){
  char* field=page==Page::SSID?ssid:password;size_t n=strlen(field),maximum=page==Page::SSID?32:64;
  if(k==KEY_ENTER){if(page==Page::SSID){if(!n)note("Enter a network name");else{page=Page::Security;context();}}else join(false);}
  else if(k==KEY_BACK){if(n)field[n-1]=0;}
  else if(k==KEY_TAB&&page==Page::Password)show=!show;
  else if(e.source==BPCInput::Source::Matrix&&e.text>=32&&e.text<=126&&n<maximum){field[n]=e.text;field[n+1]=0;}
  dirty=true;return false;
 }
 if(page==Page::Security){if(k==KEY_ENTER){page=Page::Password;password[0]=0;context();}else if(k==KEY_SPACE){password[0]=0;join(true);}return false;}
 if(k==KEY_S||k==KEY_X){int count=page==Page::Root?6:NetworkService::state().count;if(count){auto& motion=page==Page::Root?rootWheel:scanWheel;motion.step(k==KEY_S?-1:1,count);}dirty=true;return false;}
 if(page==Page::Scan){if(k==KEY_R||(!NetworkService::state().count&&k==KEY_ENTER))NetworkService::scan();else if(k==KEY_ENTER){auto e=NetworkService::entry(network);if(e){strlcpy(ssid,e->ssid,sizeof(ssid));password[0]=0;if(e->open)join(true);else{page=Page::Password;context();}}}dirty=true;return false;}
 if(k!=KEY_ENTER)return false;notice[0]=0;
 switch(selected){case 0:if(SystemSettings::get().wifiEnabled)NetworkService::disconnect();else if(NetworkService::state().saved)NetworkService::connectSaved();else {SystemSettings::setWiFiEnabled(true);note("Choose Scan or Manual to connect");}break;
 case 1:page=Page::Scan;network=0;NetworkService::scan();break;case 2:NetworkService::connectSaved();break;case 3:page=Page::SSID;ssid[0]=password[0]=0;break;case 4:NetworkService::forget();break;case 5:NetworkService::requestTimeSync();break;}
 context();return false;
}
}
#endif
