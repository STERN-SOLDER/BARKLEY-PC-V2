#include "system_ui.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "hardware.h"
#include "s3_board.h"
#include "system_battery.h"
#include "system_status.h"
#include "ui_theme.h"
#include "system_settings.h"
#include "input_status.h"
#include "keypad.h"
#include "network_service.h"
#include "clock_service.h"
#include "charge_animation.h"
#include <esp_heap_caps.h>
#include <string.h>
namespace SystemUI {
namespace {
uint16_t pixels[SystemBattery::W*SystemBattery::H],bar[SystemStatus::W*SystemStatus::H],datePixels[60*8],foreground=0xfe60;
void (*redraw)()=nullptr;bool cableBefore=false,pop=false;uint32_t popAt=0,popFrame=0;
uint32_t* popPixels=nullptr;uint8_t* glow=nullptr;uint16_t stripe[320*8];bool inTransfer=false,videoMode=false,imageMode=false,gbaMode=false,wheelList=false,sleepScreenMode=false,launchScreenMode=false;
bool dirty=true,shown=false;uint32_t last=0,lastRevision=UINT32_MAX,lastRadio=0;int lastFill=-1;
uint64_t previousBarHash=0;bool haveBarHash=false;
uint32_t settingsRevision=UINT32_MAX;char lastDate[12]={};uint8_t keyboardMode=0;
void optimizedRender(uint32_t* layer,uint32_t elapsed){
 if(!glow){ChargeAnimation::render(layer,elapsed);return;}
 unsigned fade=elapsed<200?elapsed*255/200:elapsed>2200?(ChargeAnimation::DURATION-elapsed)*255/400:255;if(elapsed>=ChargeAnimation::DURATION)fade=0;
 for(int i=0;i<320*240;++i)layer[i]=ChargeAnimation::rgba(20,235,85,unsigned(glow[i])*fade/255);
 const int fill=elapsed<1150?int(elapsed*232/1150):232;
 if(elapsed<1350){for(int y=55;y<185;++y)for(int x=24;x<297;++x){auto p=ChargeAnimation::batteryPixel(x,y,fill,fade);if(p&255)layer[y*320+x]=p;}return;}
 unsigned phase=elapsed-1350;
 for(int y=55;y<185;y+=4)for(int x=24;x<297;x+=4){auto p=ChargeAnimation::batteryPixel(x+1,y+1,fill,fade);if(!(p&255))continue;unsigned seed=((x/4)*73+(y/4)*139+17)%251,delay=seed*2,t=phase>delay?phase-delay:0;unsigned alpha=(p&255)*(t>=750?0:750-t)/750;p=(p&0xffffff00)|alpha;int px=x+(x-160)*int(t)/420,py=y+(y-120)*int(t)/380-int(t*t/30000);for(int yy=0;yy<3;++yy)for(int xx=0;xx<3;++xx)if(px+xx>=0&&px+xx<320&&py+yy>=0&&py+yy<240)layer[(py+yy)*320+px+xx]=p;}
}
void drawDate(){if(wheelList)return;char value[12];ClockService::date(value,sizeof(value));if(!dirty&&!strcmp(value,lastDate))return;memset(datePixels,0,sizeof(datePixels));for(int i=0;value[i]&&i<10;++i){auto p=SystemBattery::glyph(value[i]);for(int x=0;x<5;++x)for(int y=0;y<7;++y)if(p[x]&(1<<y))datePixels[y*60+i*6+x]=foreground;}tft.drawSystemPixels(253,228,60,8,datePixels);strlcpy(lastDate,value,sizeof(lastDate));}
}
void listMode(bool enabled){if(wheelList!=enabled){wheelList=enabled;dirty=true;}}
void videoFullscreen(bool enabled){videoMode=enabled;if(pop)tft.cancelOverlay();pop=false;dirty=true;shown=false;}
void imageFullscreen(bool enabled){imageMode=enabled;if(pop)tft.cancelOverlay();pop=false;dirty=true;shown=false;}
void gbaFullscreen(bool enabled){gbaMode=enabled;if(pop)tft.cancelOverlay();pop=false;dirty=true;shown=false;}
void sleepScreen(bool enabled){sleepScreenMode=enabled;if(pop)tft.cancelOverlay();pop=false;dirty=true;shown=false;}
void launchScreen(bool enabled){launchScreenMode=enabled;if(pop)tft.cancelOverlay();pop=false;dirty=true;shown=false;}
void transferMode(bool enabled){inTransfer=enabled;dirty=true;shown=false;}
void setRedraw(void (*callback)()){redraw=callback;}
bool serialCommand(const char* command){if(S3Board::hapticCommand(command))return true;if(ClockService::serialCommand(command)){dirty=true;return true;}if(!strcmp(command,"pc hello")||!strcmp(command,"pc ping")){NetworkService::pcHeartbeat();Serial.println("STERN_PC_ACK");dirty=true;return true;}if(!strcmp(command,"pc bye")){NetworkService::pcHeartbeat(false);Serial.println("STERN_PC_BYE");dirty=true;return true;}return false;}
bool animationActive(){return pop;}
void begin(){
 if(gbaMode)return;                                                                             
 if(!popPixels)popPixels=static_cast<uint32_t*>(heap_caps_malloc(ChargeAnimation::W*ChargeAnimation::H*sizeof(uint32_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(popPixels&&!glow){glow=static_cast<uint8_t*>(heap_caps_malloc(320*240,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));if(glow){for(int i=0;i<320*240;++i){int x=i%320,y=i/320;int dx=x<24?24-x:x>278?x-278:0,dy=y<55?55-y:y>185?y-185:0;unsigned distance=dx*dx+dy*dy,a=distance>=5184?0:unsigned(5184-distance)*90/5184;glow[i]=a*a/90;}}}
 if(!popPixels)Serial.println("System UI: alpha layer unavailable; charging pop skipped.");foreground=UITheme::load().light;NetworkService::begin();dirty=true;shown=false;lastRevision=UINT32_MAX;lastFill=-1;
}
void theme(uint16_t value){if(value!=foreground){foreground=value;dirty=true;}}
void invalidate(){dirty=true;}
__attribute__((noinline)) void poll(){
 S3Board::poll();S3Board::armScreenButton();
 if(S3Board::screenOffByButton())for(unsigned i=0;i<16&&Keypad.available(false)>0;++i){BPCInput::Event event;Keypad.readInput(event);}
 pollLidOLED();if(gbaMode||videoMode)return;NetworkService::poll();if(imageMode||sleepScreenMode||launchScreenMode||inTransfer)return;
 if(!displaysReady()){shown=false;dirty=true;if(pop)tft.cancelOverlay();pop=false;return;}
 const auto& p=S3Board::power();const uint32_t now=millis();const auto& net=NetworkService::state();const auto& settings=SystemSettings::get();
 if(keyboardMode!=InputStatus::mode()){keyboardMode=InputStatus::mode();dirty=true;}
 if(settingsRevision!=SystemSettings::revision()){settingsRevision=SystemSettings::revision();foreground=UITheme::get(settings.theme).light;dirty=true;}
 const SystemBattery::Snapshot snapshot{p.state==S3Board::BatteryState::Valid,p.chargerValid,p.charging,p.full,p.percent};
 const bool cable=S3Board::usbCableKnown()?S3Board::usbCableDetected():(p.chargerValid&&p.charging);
 const bool allowPop=!settings.chargeCeiling&&!settings.energySaving;
 if(!allowPop&&pop){tft.endOverlay();pop=false;dirty=true;}
 if(cable&&!cableBefore&&allowPop&&popPixels&&tft.beginOverlay()){pop=true;popAt=now;popFrame=now-ChargeAnimation::FRAME_MS;}cableBefore=cable;
 if(pop&&uint32_t(now-popAt)>=ChargeAnimation::DURATION){tft.endOverlay();pop=false;dirty=true;}
 if(pop&&uint32_t(now-popFrame)>=ChargeAnimation::FRAME_MS){
  optimizedRender(popPixels,now-popAt);
  for(int y=0;y<240;y+=8){tft.copyBackgroundStripe(y,8,stripe);for(int i=0;i<320*8;++i)stripe[i]=ChargeAnimation::blend(stripe[i],popPixels[y*320+i]);tft.drawOverlayPixels(0,y,320,8,stripe);S3Board::pollEncoder();}
  popFrame=now;
 }
 const int fill=ChargingIcon::filling(14,p.percent,SystemBattery::animated(snapshot),now);drawDate();
 if(!dirty&&shown&&lastRevision==p.revision&&fill==lastFill&&uint32_t(now-lastRadio)<350)return;
 if(!dirty&&shown&&uint32_t(now-last)<80)return;
 SystemBattery::render(pixels,snapshot,foreground,now);char clock[12];ClockService::text(clock,sizeof(clock));clock[5]=0;
 SystemStatus::render(bar,foreground,pixels,inTransfer,cable,NetworkService::pcConnected(),net.connected,net.bars,net.bleActive,clock,now,net.apActive,net.apClients,keyboardMode);
                                                                            
 uint64_t hash=1469598103934665603ULL;for(auto pixel:bar)hash=(hash^pixel)*1099511628211ULL;
 if(dirty||!shown||!haveBarHash||hash!=previousBarHash)tft.drawSystemPixels(1,2,SystemStatus::W,SystemStatus::H,bar);
 previousBarHash=hash;haveBarHash=true;
 dirty=false;shown=true;last=lastRadio=now;lastRevision=p.revision;lastFill=fill;
}
}
#endif
