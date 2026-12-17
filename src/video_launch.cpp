#include "video_launch.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "video_launch_raster.h"
#include "video_launch_assets_data.h"
#include "hardware.h"
#include "s3_board.h"
#include "system_ui.h"
namespace VideoLaunch {
namespace {bool running=false,shown=false;uint16_t stripe[320*8];uint32_t started=0,last=0,revision=UINT32_MAX;uint8_t value=0,drawn=255;
void draw(){
 if(!running||!displaysReady()){shown=false;return;}
 uint32_t now=millis();const auto& p=S3Board::power();
 bool finished=value==100&&drawn!=100;if(shown&&!finished&&uint32_t(now-last)<33)return;
 VideoLaunchRaster::Model m;m.percent=value;m.elapsed=now-started;m.battery=SystemBattery::Snapshot(p.state==S3Board::BatteryState::Valid,p.chargerValid,p.charging,p.full,p.percent);
 bool swap=tft.getSwapBytes();tft.resetViewport();tft.setSwapBytes(true);
 for(int y=0;y<240;y+=8){if(shown&&y>=24&&y<176)continue;if(shown&&y<24&&p.revision==revision)continue;
  VideoLaunchRaster::render({stripe,320,240,y,8},m);tft.pushImage(0,y,320,8,stripe);S3Board::pollEncoder();}
 tft.setSwapBytes(swap);last=now;revision=p.revision;drawn=value;shown=true;
}}
bool active(){return running;}
void begin(){running=true;shown=false;value=0;drawn=255;revision=UINT32_MAX;started=millis();SystemUI::launchScreen(true);draw();}
void progress(const char* phase,uint8_t percent){if(!running)return;uint8_t next=VideoLaunchRaster::milestone(phase,percent);if(next>value)value=next;SystemUI::poll();draw();}
void end(){if(!running)return;running=false;shown=false;SystemUI::launchScreen(false);if(displaysReady()){tft.resetViewport();tft.fillRect(0,0,320,240,TFT_BLACK);}SystemUI::invalidate();}
}
#endif
