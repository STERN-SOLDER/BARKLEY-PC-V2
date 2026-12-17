#include "keyboard_guide.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "guide_scroll.h"
#include "keyboard_guide_data.h"
#include "hardware.h"
#include "keypad.h"
#include "system_ui.h"
#include "s3_board.h"
namespace KeyboardGuide {
namespace {KeyboardHelp::Scroll scroll;bool running=false,footerShown=false;uint32_t repeatAt=0;int held=0;uint16_t stripe[320*8];constexpr int TOP=24,HEIGHT=204,MAXIMUM=KeyboardGuideAssets::HEIGHT-HEIGHT;}
void begin(){running=true;footerShown=false;scroll=KeyboardHelp::Scroll();held=0;SystemUI::listMode(true);}
void close(){running=false;held=0;SystemUI::listMode(false);}
void invalidate(){scroll.dirty=true;footerShown=false;}
bool input(const BPCInput::Event& e){
 if(!running)return false;
 if(e.kind==BPCInput::Kind::Release&&e.source==BPCInput::Source::Matrix&&(e.sw==5||e.sw==6)){held=0;return false;}
 if(!e.pressed())return false;
 if(e.key==KEY_ESC)return true;
 const KeyCode key=BPCInput::listKey(e);if(key!=KEY_UP&&key!=KEY_DOWN)return false;
 int direction=key==KEY_UP?-1:1;scroll.step(direction,MAXIMUM);
 if(e.source==BPCInput::Source::Matrix){held=direction;repeatAt=millis()+350;}
 return false;
}
void poll(){
 if(!running||!displaysReady())return;uint32_t now=millis();
 if(held&&!Keypad.isSwitchPressed(held<0?5:6))held=0;
 if(held&&int32_t(now-repeatAt)>=0){scroll.step(held,MAXIMUM);repeatAt=now+90;}
 if(!scroll.frame(now))return;
 const bool swap=tft.getSwapBytes();tft.resetViewport();tft.setSwapBytes(true);
 for(int y=0;y<HEIGHT;y+=8){int rows=HEIGHT-y<8?HEIGHT-y:8;
  uint8_t indexed[160];
  for(int row=0;row<rows;++row){
   KeyboardGuideAssets::pixels.decode(scroll.position+y+row,indexed);
   uint16_t* line=stripe+row*320;
   for(int x=0;x<160;++x){
    *line++=KeyboardGuideAssets::palette[indexed[x]>>4];
    *line++=KeyboardGuideAssets::palette[indexed[x]&15];
   }
  }
  tft.pushImage(0,TOP+y,320,rows,stripe);S3Board::pollEncoder();
 }
                                                                                 
 if(!footerShown){
 for(int i=0;i<320*8;++i)stripe[i]=0;
 tft.pushImage(0,228,320,8,stripe);tft.pushImage(0,236,320,4,stripe);
 tft.setSwapBytes(swap);tft.setTextSize(1);tft.setTextColor(0xffe0,TFT_BLACK);tft.setCursor(5,231);tft.print("S/X scroll  Encoder scroll  Q/ESC back");footerShown=true;
 }else tft.setSwapBytes(swap);
}
}
#endif
