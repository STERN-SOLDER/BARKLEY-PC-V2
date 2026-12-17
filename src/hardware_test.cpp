#include "hardware_test.h"
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
#include "hardware.h"
#include "s3_board.h"
#include "s3_diagnostics.h"
#include "keypad.h"
#include "display_transfer.h"
#include "diagnostic_signals.h"
#include <esp_heap_caps.h>
#include "classic_list.h"
#include "wheel_menu.h"
#include <stdarg.h>
#include <string.h>
namespace HardwareTest {
namespace {
enum Page:int { OLED,Sound,Buttons,Keyboard,Encoder,LED,Card,Battery,Hall,Vibration,Memory,System,Colors,Count };
const char* const labels[]={"OLED / I2C animation","Sound / speaker","Buttons 1-4 / FPC","Keyboard / 23 keys","Encoder / movement","LED / rainbow","microSD / read-only","Battery / charging","Hall / magnet","Vibration motor","RAM / PSRAM samples","System overview","Display / colors"};
bool running=false,menu=true,dirty=true,full=true,spriteReady=false,mcpOK=false,wasTest=false,bannerVisible=false;
ClassicList::State list;int& selected=list.cursor;
uint16_t light=0xFE60,dim=0x9300;uint8_t menuTextSize=1;
uint32_t lastFrame=0,lastInputs=0,lastOLED=0,lastRefresh=0,lastMotion=0,entered=0,buttonUntil=0,enterHeldAt=0;
uint32_t seen=0,held=0,presses=0,lastSW=0,encoderBasePlus=0,encoderBaseMinus=0,encoderBaseInvalid=0;bool lastDown=false;
DiagnosticSignal buttons[4],hall;uint8_t lastButton=0;
S3Board::MCPState mcp;
char message[49]={},detail[49]={};
TFT_eSprite canvas(&tft);
uint8_t* mem[2]={};bool memOK[2]={},memAllocated[2]={};unsigned memBank=0,memPass=0,memOffset=0;bool memReading=false;
constexpr unsigned SAMPLE=32768,CHUNK=512;
void messagef(const char* format,...){va_list args;va_start(args,format);vsnprintf(message,sizeof(message),format,args);va_end(args);dirty=true;}
void freeMemory(){for(auto& p:mem){if(p)heap_caps_free(p);p=nullptr;}}
void stopOutputs(){if(BoardDiagnostics::activeTest())BoardDiagnostics::command("diag stop");wasTest=false;freeMemory();}
void oledText(const char* a,const char* b,const char* c){
 if(!oledOK||!displaysReady())return;
 display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(0,0);
 display.println(a);display.println(b);display.println(c);
 if(!presentOLED()&&displaysReady()){oledOK=false;dirty=true;}
}
bool startOLED(){
 if(oledOK)return true;
 for(uint8_t address:{uint8_t(0x3C),uint8_t(0x3D)}){
  if(S3Board::oledProbe(address)&&display.begin(SSD1306_SWITCHCAPVCC,address,false,false)){
   oledOK=true;oledAddress=address;return true;
  }
 }
 return false;
}
void sdTest(){
 if(!displaysReady()){messagef("SKIP: shared display/SD bus off");return;}
 if(!mountSD(false)){messagef("SD mount FAILED / absent or format");strlcpy(detail,"No format, erase or file writes",sizeof(detail));return;}
 uint8_t sector[512];bool ok=SD.readRAW(sector,0);
 messagef("Sector 0 read: %s",ok?"PASS":"FAIL");
 snprintf(detail,sizeof(detail),"Card capacity: %llu MiB",(unsigned long long)(SD.cardSize()/1048576));
}
void memoryStart(){
 freeMemory();memBank=memPass=memOffset=0;memReading=false;
 mem[0]=(uint8_t*)heap_caps_malloc(SAMPLE,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 mem[1]=(uint8_t*)heap_caps_malloc(SAMPLE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 memAllocated[0]=memOK[0]=mem[0];memAllocated[1]=memOK[1]=mem[1];messagef("Testing 32 KiB allocated samples");
}
uint8_t pattern(unsigned offset){return memPass==0?0:memPass==1?255:uint8_t(offset^(offset>>8));}
void memoryFinished(){
 messagef("RAM %s / PSRAM %s",!memAllocated[0]?"SKIP":memOK[0]?"PASS":"FAIL",!memAllocated[1]?"SKIP":memOK[1]?"PASS":"FAIL");
 strlcpy(detail,"32 KiB each; SKIP=allocation unavailable",sizeof(detail));
}
void memoryPoll(){
 if(menu||selected!=Memory||memBank>=2)return;
 if(!mem[memBank]){++memBank;memPass=memOffset=0;memReading=false;if(memBank>=2)memoryFinished();return;}
 const unsigned end=memOffset+CHUNK;
 for(unsigned i=memOffset;i<end;++i){
  if(memReading){if(mem[memBank][i]!=pattern(i)){memOK[memBank]=false;heap_caps_free(mem[memBank]);mem[memBank]=nullptr;break;}}
  else mem[memBank][i]=pattern(i);
 }
 memOffset=end;
 if(memOffset>=SAMPLE){memOffset=0;if(!memReading)memReading=true;else{memReading=false;++memPass;}}
 if(memPass>=3){heap_caps_free(mem[memBank]);mem[memBank]=nullptr;++memBank;memPass=memOffset=0;memReading=false;}
 if(memBank>=2)memoryFinished();
}
void startPage(){WheelMenu::leave();
 stopOutputs();Serial.printf("[HW TEST] OPEN %s; ENTER=SW21\r\n",labels[selected]);menu=false;entered=millis();enterHeldAt=0;full=dirty=true;message[0]=detail[0]=0;
 switch(selected){
 case OLED:messagef(startOLED()?"OLED ready / animation running":"OLED missing / no ACK at 3C or 3D");strlcpy(detail,"ENTER: probe again / ESC: back",sizeof(detail));break;
 case Buttons:messagef("Press ANY of the four FPC buttons");lastButton=0;break;
 case Sound:BoardDiagnostics::command("diag audio");wasTest=BoardDiagnostics::activeTest();messagef(wasTest?"Playing quiet 500 Hz tone...":"Could not start I2S / amp test");strlcpy(detail,"Listen: output has no feedback pin",sizeof(detail));break;
 case LED:BoardDiagnostics::command("diag led");wasTest=BoardDiagnostics::activeTest();messagef(wasTest?"Both LEDs: 30-second rainbow":"LED driver could not start");strlcpy(detail,"Brightness 48/255; inspect both LEDs",sizeof(detail));break;
 case Vibration:BoardDiagnostics::command("diag vibrate");wasTest=BoardDiagnostics::activeTest();messagef(wasTest?"One 150 ms pulse":"Could not enable motor output");strlcpy(detail,"Motor response needs observation",sizeof(detail));break;
 case Card:sdTest();break;
 case Memory:memoryStart();break;
 case Colors:BoardDiagnostics::command("diag display");wasTest=BoardDiagnostics::activeTest();messagef("RGB / white pattern for 2.5 seconds");break;
 case Encoder:S3Board::inspectMCP(mcp);encoderBasePlus=mcp.encoderPlus;encoderBaseMinus=mcp.encoderMinus;encoderBaseInvalid=mcp.encoderInvalid;messagef("One detent = one list step");break;
 case Keyboard:messagef("Press and release every switch");break;
 case Hall:messagef("Bring a magnet, then remove it");strlcpy(detail,"LOW may cut display power via U1",sizeof(detail));break;
 default:break;
 }
}
void step(int direction){list.step(direction,Count);dirty=true;}
template<class G> void line(G& g,uint16_t light,uint16_t dim,int row,const char* text,bool strong=false){g.setTextFont(1);g.setTextSize(1);g.setTextColor(strong?light:dim,TFT_BLACK);g.setCursor(5,3+row*14);g.print(text);}
template<class G> void linef(G& g,uint16_t light,uint16_t dim,int row,const char* format,...){char b[51];va_list args;va_start(args,format);vsnprintf(b,sizeof(b),format,args);va_end(args);line(g,light,dim,row,b,true);}
template<class G> void render(G& g,uint16_t light,uint16_t dim){
 g.fillRect(0,0,318,150,TFT_BLACK);g.setTextWrap(false);
 if(menu){ClassicList::frame(g,list,Count,[](int i){return labels[i];},0,0,light,dim,menuTextSize);return;}
 switch(selected){
 case OLED:
  line(g,light,dim,0,message,true);if(oledOK)linef(g,light,dim,2,"I2C address: 0x%02X",oledAddress);else line(g,light,dim,2,"Probed 0x3C and 0x3D: no reply");line(g,light,dim,3,oledOK?"Look at OLED: moving orb + scan line":"Check OLED power, SDA/SCL and address");
  line(g,light,dim,5,oledOK?"Live frames sent (not a pixel sensor)":"No automatic PASS without I2C ACK");
  if(oledOK)linef(g,light,dim,6,"Animation time: %lu s",(unsigned long)((millis()-entered)/1000));
  line(g,light,dim,8,detail);break;
 case Sound:case LED:case Vibration:case Colors:
  line(g,light,dim,0,message,true);line(g,light,dim,2,detail);line(g,light,dim,4,"ENTER: repeat   ESC: stop / back");line(g,light,dim,6,"Visual / audible confirmation needed");break;
 case Buttons:{
  if(!mcpOK){line(g,light,dim,0,"MCP23S17 unavailable: inputs UNKNOWN",true);break;}
  g.setTextColor(light,TFT_BLACK);g.setTextSize(2);g.setCursor(5,3);
  if(lastButton){g.print("BUTTON ");g.print(lastButton);g.print(buttons[lastButton-1].stable?" UP":" DOWN");}
  else g.print("PRESS ANY BUTTON");
  for(unsigned n=0;n<4;++n){
   const bool down=buttons[n].initialized&&!buttons[n].stable;
   const int x=5+(n%2)*155,y=29+(n/2)*49;
   g.fillRoundRect(x,y,149,44,4,down?light:TFT_BLACK);g.drawRoundRect(x,y,149,44,4,light);
   g.setTextSize(1);g.setTextColor(down?TFT_BLACK:light,down?light:TFT_BLACK);g.setCursor(x+5,y+6);
   g.print("BUTTON ");g.print(n+1);g.print(down?" PRESSED":" RELEASED");
   g.setCursor(x+5,y+23);g.print("GPB");g.print(n);g.print(" edges ");g.print(buttons[n].transitions);
  }
  line(g,light,dim,9,"All 4 inputs are live / active LOW");break;
 }
 case Keyboard:
  linef(g,light,dim,0,"TCA8418: %s / seen %u of 23",Keypad.ready()?"READY":"MISSING",__builtin_popcount(seen));
  linef(g,light,dim,1,"Last: SW%lu %s / press count %lu",(unsigned long)lastSW,lastDown?"DOWN":"UP",(unsigned long)presses);
  for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;int x=5+(sw/4)*49,y=36+(sw%4)*24;
   const uint32_t bit=1u<<sw;g.fillRoundRect(x,y,44,20,4,(held&bit)?light:TFT_BLACK);g.drawRoundRect(x,y,44,20,4,(seen&bit)?light:dim);
   g.setTextSize(1);g.setTextColor((held&bit)?TFT_BLACK:light,(held&bit)?light:TFT_BLACK);g.setCursor(x+5,y+6);g.print("SW");g.print(sw);
  }break;
 case Encoder:
  if(!mcpOK){line(g,light,dim,0,"MCP unavailable: encoder UNKNOWN",true);break;}
  linef(g,light,dim,0,"A=%u B=%u",bool(mcp.pinsB&0x40),bool(mcp.pinsB&0x80));
  linef(g,light,dim,2,"Session steps: +%lu  -%lu",(unsigned long)(mcp.encoderPlus-encoderBasePlus),(unsigned long)(mcp.encoderMinus-encoderBaseMinus));
  linef(g,light,dim,4,"Invalid Gray jumps: %lu",(unsigned long)(mcp.encoderInvalid-encoderBaseInvalid));
  line(g,light,dim,6,"Turn one detent, check one increment");line(g,light,dim,8,"4 kHz target / background sampling");break;
 case Card:
  line(g,light,dim,0,message,true);line(g,light,dim,2,detail);linef(g,light,dim,4,"Socket CD: %s",mcpOK?((mcp.pinsA&1)?"HIGH":"LOW"):"UNKNOWN");
  line(g,light,dim,6,"No formatting / no file writes");line(g,light,dim,8,"ENTER: remount + read sector 0");break;
 case Battery:{
  const auto& p=S3Board::power();line(g,light,dim,0,S3Board::batteryStateText(),true);
  if(p.state==S3Board::BatteryState::Valid){linef(g,light,dim,2,"BAT+ voltage: %u mV",p.millivolts);linef(g,light,dim,3,"Estimated charge: %u%%",p.percent);}
  line(g,light,dim,5,S3Board::chargeStateText(),true);linef(g,light,dim,6,"Gauge error %u / charger error %u",p.gaugeError,p.chargerError);
  line(g,light,dim,8,"Physical cell presence not detectable");break;
 }
 case Hall:
  linef(g,light,dim,0,"GPIO16: %s",hall.stable?"HIGH":"LOW");linef(g,light,dim,2,"Transitions: %lu",(unsigned long)hall.transitions);
  linef(g,light,dim,3,"Both states observed: %s",hall.sawHigh&&hall.sawLow?"YES":"NO");line(g,light,dim,5,"Magnet also controls display supply");line(g,light,dim,7,"Remove magnet to see saved changes");break;
 case Memory:
  line(g,light,dim,0,message,true);line(g,light,dim,2,detail);if(memBank<2)linef(g,light,dim,4,"Bank %u / 2, pattern %u / 3",memBank+1,memPass+1);else line(g,light,dim,4,"Sample verification finished");
  line(g,light,dim,6,"Allocated samples only, no flash writes");line(g,light,dim,8,"ENTER: repeat   ESC: cancel");break;
 case System:
  linef(g,light,dim,0,"ESP32-S3 / CPU %u MHz",ESP.getCpuFreqMHz());linef(g,light,dim,1,"Flash %lu MiB / PSRAM %lu KiB",(unsigned long)(ESP.getFlashChipSize()/1048576),(unsigned long)(ESP.getPsramSize()/1024));
  linef(g,light,dim,3,"Free internal heap %u KiB",unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)/1024));
  linef(g,light,dim,4,"MCP %s / TCA %s / OLED %s",mcpOK?"OK":"?",Keypad.ready()?"OK":"?",oledOK?"OK":"?");
  line(g,light,dim,6,"Hardware tests run inside shell app0");line(g,light,dim,8,"No microSD application required");break;
 default:break;
 }
}
void draw(){
 if(menu){WheelMenu::draw(list,Count,[](int i){return labels[i];},light,menuTextSize,0,24,320,216,"HARDWARE TEST");full=dirty=false;lastFrame=millis();return;}
 if(full){tft.fillRect(1,24,318,196,TFT_BLACK);tft.setTextFont(1);tft.setTextSize(2);tft.setTextColor(light,TFT_BLACK);tft.setCursor(10,29);tft.print("HW / TEST");
  tft.setTextSize(1);tft.setTextColor(dim,TFT_BLACK);tft.setCursor(10,51);tft.print(menu?"BUILT-IN / NO SD REQUIRED":labels[selected]);full=false;}
 if(spriteReady){canvas.resetViewport();render(canvas,1,2);DisplayTransfer::push(canvas,1,menu?77:64,0,0,318,menu?144:150);}else{tft.setViewport(1,menu?77:64,318,menu?144:150);render(tft,light,dim);tft.resetViewport();}
 tft.fillRect(8,220,304,15,TFT_BLACK);tft.setTextSize(1);tft.setTextColor(dim,TFT_BLACK);tft.setCursor(9,224);
 if(uint32_t(millis()-buttonUntil)<800u&&lastButton){tft.print("BUTTON ");tft.print(lastButton);tft.print(" pressed");}
 else tft.print(menu?"ENC / S X move  ENTER test  ESC shell":selected==Keyboard?"Hold ENTER 1s: back (all keys captured)":"ENTER repeat  ESC test menu");
 dirty=false;lastFrame=millis();
}
void updateOLED(uint32_t now){
 if(!oledOK||!displaysReady()||uint32_t(now-lastOLED)<125)return;
 lastOLED=now;
 if((menu||selected!=Buttons)&&lastButton&&uint32_t(now-buttonUntil)<800u){char b[24];snprintf(b,sizeof(b),"BUTTON %u",lastButton);oledText("HARDWARE TEST",b,"PRESSED / FPC INPUT");return;}
 if(!menu&&selected==Buttons){
  char title[24],states[24];
  if(lastButton)snprintf(title,sizeof(title),"BUTTON %u %s",lastButton,buttons[lastButton-1].stable?"RELEASED":"PRESSED");
  else snprintf(title,sizeof(title),"PRESS BUTTON 1-4");
  snprintf(states,sizeof(states),"1:%s 2:%s 3:%s 4:%s",buttons[0].stable?"-":"X",buttons[1].stable?"-":"X",buttons[2].stable?"-":"X",buttons[3].stable?"-":"X");
  oledText("FPC BUTTON TEST",mcpOK?title:"MCP INPUTS UNKNOWN",mcpOK?states:"Check MCP connection");return;
 }
 if(!menu&&selected==OLED){
  display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(0,0);display.print("OLED / I2C ANIMATION");
  const int x=8+int((now/25)%112);display.drawCircle(x,22,5,SSD1306_WHITE);display.drawFastHLine(max(0,x-20),22,12,SSD1306_WHITE);
  display.drawFastVLine((now/20)%128,12,20,SSD1306_WHITE);
  if(!presentOLED()&&displaysReady()){oledOK=false;messagef("OLED transfer failed / ACK missing");}return;
 }
 char b[32];snprintf(b,sizeof(b),"%s",Keypad.inputModeName());
 oledText("HARDWARE TEST",menu?labels[selected]:message[0]?message:labels[selected],b);
}
}
void begin(uint16_t bright,uint16_t muted,uint8_t textSize){
 if(running)return;
 light=bright;dim=muted;menuTextSize=textSize;running=true;menu=true;full=dirty=true;lastFrame=lastInputs=lastRefresh=lastOLED=lastMotion=0;bannerVisible=false;
 list.reset();lastButton=0;seen=held=presses=0;
 for(auto& b:buttons)b=DiagnosticSignal();hall=DiagnosticSignal();
 canvas.setColorDepth(4);spriteReady=canvas.createSprite(318,150)!=nullptr;
 if(spriteReady){canvas.setPaletteColor(0,TFT_BLACK);canvas.setPaletteColor(1,light);canvas.setPaletteColor(2,dim);}
}
void close(){if(!running)return;stopOutputs();running=false;if(spriteReady)canvas.deleteSprite();spriteReady=false;}
bool active(){return running;}
void invalidate(){dirty=full=true;}
void matrix(uint8_t raw,uint8_t row,uint8_t col){
 if(!running||row>=4||col>=6||(row==3&&col==2))return;
 const unsigned sw=col*4+row;const uint32_t bit=1u<<sw;
 const bool down=raw&0x80,wasHeld=held&bit;
 if(down)held|=bit;else held&=~bit;
 if(!down&&sw==21)enterHeldAt=0;
 if(menu||selected!=Keyboard)return;
 lastDown=down;lastSW=sw;
 if(down){if(!wasHeld)++presses;seen|=bit;}
 if(sw==21&&down)enterHeldAt=millis();
 dirty=true;
}
void input(const BPCInput::Event& e){
 if(!running)return;
 if(!menu&&selected==Keyboard)return;                                                                            
 if(e.kind==BPCInput::Kind::ModeChanged){dirty=true;return;}
 if(!e.pressed())return;
 if(e.key==KEY_ESC){if(menu)close();else{stopOutputs();menu=true;full=dirty=true;}return;}
 if(menu){if(e.key==KEY_UP)step(-1);else if(e.key==KEY_DOWN)step(1);else if(e.key==KEY_ENTER)startPage();}
 else if(e.key==KEY_ENTER)startPage();
}
void poll(bool displayAvailable){
 if(!running)return;
 const uint32_t now=millis();
 if(uint32_t(now-lastInputs)>=10){
  lastInputs=now;if(hall.sample(digitalRead(16)!=LOW,now))dirty=true;
  const bool previous=mcpOK;mcpOK=S3Board::inspectMCP(mcp);if(previous!=mcpOK)dirty=true;
  if(mcpOK)for(unsigned i=0;i<4;++i){
   if(buttons[i].sample(mcp.pinsB&(1u<<i),now)){dirty=true;if(!buttons[i].stable){lastButton=i+1;buttonUntil=now;lastOLED=now-125;}}
  }
 }
 const bool visible=lastButton&&uint32_t(now-buttonUntil)<800u;
 if(visible!=bannerVisible){bannerVisible=visible;dirty=true;}
 memoryPoll();
 if(wasTest&&!BoardDiagnostics::activeTest()){
  wasTest=false;if(selected==Sound)messagef("Tone ended / confirm sound by ear");else if(selected==LED)messagef("Rainbow ended / status restored");else if(selected==Vibration)messagef("Pulse complete / motor output OFF");
  else if(selected==Colors)messagef("Pattern ended / inspect colors");full=dirty=true;
 }
 if(!menu&&selected==Keyboard&&enterHeldAt&&Keypad.isSwitchPressed(21)&&uint32_t(now-enterHeldAt)>=1000){menu=true;full=dirty=true;enterHeldAt=0;}
 if(menu&&uint32_t(now-lastMotion)>=30){lastMotion=now;const bool wasMoving=list.moving();list.animate();if(wasMoving)dirty=true;}
 if(uint32_t(now-lastRefresh)>=350){lastRefresh=now;if(!menu)dirty=true;}
 if(displayAvailable){if(dirty&&uint32_t(now-lastFrame)>=30)draw();updateOLED(now);}
}
}
#endif
