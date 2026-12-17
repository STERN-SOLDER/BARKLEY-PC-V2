#include "sleep_screen.h"
#include "sleep_raster.h"
#include "sleep_assets_data.h"
#include "hardware.h"
#include "s3_board.h"
#include "system_ui.h"
#if CONFIG_IDF_TARGET_ESP32S3
namespace SleepScreen {
namespace {bool running=false,shown=false;uint16_t stripe[320*8];uint32_t last=0,lastRevision=UINT32_MAX,lastElapsed=UINT32_MAX;}
void begin(){running=true;shown=false;last=0;lastRevision=UINT32_MAX;SystemUI::sleepScreen(true);draw(0);}
void draw(uint32_t elapsed){
 if(!running)return;if(!displaysReady()){shown=false;return;}
 const auto& p=S3Board::power();const uint32_t now=millis();const uint32_t clipped=elapsed>SleepRaster::DURATION?SleepRaster::DURATION:elapsed;
 const bool finished=clipped==SleepRaster::DURATION&&lastElapsed!=SleepRaster::DURATION;
 if(shown&&!finished&&uint32_t(now-last)<SleepRaster::FRAME_MS)return;
 if(shown&&clipped==lastElapsed&&p.revision==lastRevision)return;
 SleepRaster::Model m;m.elapsed=clipped;m.battery=SystemBattery::Snapshot(p.state==S3Board::BatteryState::Valid,p.chargerValid,p.charging,p.full,p.percent);
 bool swap=tft.getSwapBytes();tft.resetViewport();tft.setSwapBytes(true);
 for(int y=0;y<240;y+=8){if(shown&&y>=24&&y<168)continue;if(shown&&y<24&&p.revision==lastRevision)continue;if(shown&&y>=168&&clipped==lastElapsed)continue;
  SleepRaster::render({stripe,320,240,y,8},m);tft.pushImage(0,y,320,8,stripe);S3Board::pollEncoder();}
 tft.setSwapBytes(swap);shown=true;last=now;lastRevision=p.revision;lastElapsed=clipped;
}
void end(){if(!running)return;running=false;shown=false;SystemUI::sleepScreen(false);if(displaysReady()){tft.resetViewport();tft.fillRect(0,0,320,240,TFT_BLACK);}SystemUI::invalidate();}
}
#endif
