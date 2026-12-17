#include "keyboard_test.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "keyboard_test_model.h"
#include "keypad.h"
#include "hardware.h"
#include "system_ui.h"
#include "display_transfer.h"
#include <stdio.h>
namespace KeyboardTest {
namespace {
KeyboardTestModel::State state;bool running=false,dirty=false,spriteReady=false;
uint16_t bright=0xfe60,dim=0x9300;uint32_t lastFrame=0;uint8_t lastMode=255;
char action[48]="Press and release every key";TFT_eSprite panel(&tft);
template<class G>void render(G& g,bool indexed){
 const uint16_t fg=indexed?1:bright,muted=indexed?2:dim,done=indexed?3:uint16_t(0x4dd9),bg=0;
 g.fillRect(0,0,320,216,bg);g.setTextFont(1);g.setTextSize(1);g.setTextWrap(false,false);
 auto line=[&](int x,int y,const char* s,uint16_t color){g.setTextColor(color,bg);g.setCursor(x,y);g.print(s);};
 line(6,5,"KEYBOARD TEST / REV05",fg);
 char value[54];snprintf(value,sizeof(value),"%s%s / %s / checked %u/23",Keypad.automaticDetection()?"AUTO > ":"",Keypad.gpioRecovery()?"GPIO":"FIFO",Keypad.inputModeName(),state.checked());line(6,19,value,fg);
 if(state.lastSW<24){snprintf(value,sizeof(value),"SW%u R%u C%u %s / held %u",state.lastSW,state.lastSW%4,state.lastSW/4,state.down?"DOWN":"UP",__builtin_popcount(state.held));line(6,33,value,muted);}
 else line(6,33,"23 physical keys / SW11 not fitted",muted);
 line(6,47,action,fg);
 for(const auto& key:KeyboardTestModel::keys){
  const uint32_t bit=1u<<key.sw;const bool held=(state.held&bit)!=0,checked=(state.released&bit)!=0;
  const uint16_t border=held?fg:checked?done:muted;
  g.fillRoundRect(key.x,key.y,key.w,key.h,4,held?fg:bg);g.drawRoundRect(key.x,key.y,key.w,key.h,4,border);
  g.setTextColor(held?bg:muted,held?fg:bg);g.setCursor(key.x+3,key.y+3);g.print("SW");g.print(key.sw);
  g.setTextColor(held?bg:fg,held?fg:bg);g.setCursor(key.x+3,key.y+15);g.print(key.label);
 }
 snprintf(value,sizeof(value),"ENC %+ld",(long)state.encoder);line(255,66,value,muted);
 line(6,188,Keypad.ready()?Keypad.backendStatus():"Scanner unavailable / use PuTTY",muted);
 line(6,203,"Hold CTRL + ENTER: back / FN: layers 1/2/3",fg);
}
}
void begin(uint16_t b,uint16_t d){
 bright=b;dim=d;running=dirty=true;lastMode=255;lastFrame=millis()-30;
 uint32_t held=0;for(uint8_t sw=0;sw<24;++sw)if(Keypad.isSwitchPressed(sw))held|=1u<<sw;
 state.reset(held);snprintf(action,sizeof(action),"Press and release every key");
 panel.setColorDepth(4);spriteReady=panel.createSprite(320,216)!=nullptr;
 if(spriteReady){panel.setPaletteColor(0,0);panel.setPaletteColor(1,bright);panel.setPaletteColor(2,dim);panel.setPaletteColor(3,0x4dd9);}
 SystemUI::listMode(true);
}
void close(){if(!running)return;running=false;panel.deleteSprite();spriteReady=false;SystemUI::listMode(false);}
void invalidate(){dirty=true;}
void matrix(uint8_t raw){if(running&&state.raw(raw))dirty=true;}
bool input(const BPCInput::Event& e){
 if(!running)return false;
 if(e.source==BPCInput::Source::Encoder){state.encoder+=e.delta;dirty=true;return false;}
 if(e.kind!=BPCInput::Kind::Release){
  if(e.kind==BPCInput::Kind::ModeChanged)snprintf(action,sizeof(action),"FN: layer %u / %s",unsigned(e.mode)+1,Keypad.inputModeName());
  else if(e.text>=32&&e.text<=126)snprintf(action,sizeof(action),"Action: %s / character '%c'",Keypad.keyName(e.key),e.text);
  else snprintf(action,sizeof(action),"Action: %s",Keypad.keyName(e.key));
 }
 dirty=true;return state.back(e);
}
void poll(){
 if(!running||!displaysReady())return;
 const uint8_t mode=uint8_t(Keypad.inputMode())+uint8_t(Keypad.gpioRecovery()?4:0)+uint8_t(Keypad.detectingBackend()?8:0);
 if(mode!=lastMode){dirty=true;lastMode=mode;}
 if(!dirty||uint32_t(millis()-lastFrame)<30)return;lastFrame=millis();dirty=false;
 if(spriteReady){render(panel,true);DisplayTransfer::push(panel,0,24,0,0,320,216);}
 else{tft.setViewport(0,24,320,216);render(tft,false);tft.resetViewport();}
}
}
#endif
