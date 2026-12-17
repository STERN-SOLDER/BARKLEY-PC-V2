#include "wheel_menu.h"
#include "wheel_assets_data.h"
#include "hardware.h"
#include "system_ui.h"
#include <esp_heap_caps.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#endif
namespace WheelMenu {
namespace {uint16_t* pixels=nullptr;bool tried=false;uint16_t stripe[320*8];}
void begin(){if(!tried){tried=true;pixels=(uint16_t*)heap_caps_malloc(320*216*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}}
void leave(){SystemUI::listMode(false);}
void drawPrepared(const WheelRaster::Model& model,int x,int y,int w,int h){
 if(!displaysReady()||w<1||w>320||h<1||h>216||x<0||y<0||x+w>320||y+h>240)return;
 SystemUI::listMode(true);begin();bool swap=tft.getSwapBytes();tft.setSwapBytes(true);
 if(pixels){WheelRaster::render({pixels,w,h,0,h},model);for(int row=0;row<h;row+=8){int n=h-row<8?h-row:8;tft.pushImage(x,y+row,w,n,pixels+row*w);
#if CONFIG_IDF_TARGET_ESP32S3
 S3Board::pollEncoder();
#endif
 }}else{for(int row=0;row<h;row+=8){int n=h-row<8?h-row:8;WheelRaster::render({stripe,w,h,row,n},model);tft.pushImage(x,y+row,w,n,stripe);
#if CONFIG_IDF_TARGET_ESP32S3
 S3Board::pollEncoder();
#endif
 }}tft.setSwapBytes(swap);
}
}
