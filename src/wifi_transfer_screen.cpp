#include "wifi_transfer_screen.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "wifi_assets_data.h"
#include "hardware.h"
#include "s3_board.h"
namespace WiFiTransferScreen {
namespace {uint16_t stripe[320*8];uint8_t qrModules[400];QRCode qr;bool valid=false,shown=false,wasConnected=false,wasURL=false;char payload[112]={};uint32_t last=0;WiFiTransferRaster::Model previous;
bool sameBattery(const SystemBattery::Snapshot& a,const SystemBattery::Snapshot& b){return a.valid==b.valid&&a.percent==b.percent&&a.chargerValid==b.chargerValid&&a.charging==b.charging&&a.full==b.full;}}
void reset(){valid=shown=false;payload[0]=0;memset(qrModules,0,sizeof(qrModules));}
void invalidate(){shown=false;}
void draw(const WiFiTransferRaster::Model& input,bool urlQR,bool force){
 if(!displaysReady()){shown=false;return;}
 WiFiTransferRaster::Model m=input;uint32_t now=millis();
 const bool animation=m.connected&&(m.state==WiFiTransferRaster::State::Receiving||m.state==WiFiTransferRaster::State::Checking);
 const bool layout=!shown||m.connected!=wasConnected;
 const bool battery=layout||!sameBattery(m.battery,previous.battery);
 const bool changed=layout||m.state!=previous.state||m.percent!=previous.percent||battery||urlQR!=wasURL;
 if(!layout&&!force&&!changed&&(!animation||uint32_t(now-last)<50))return;
 if(!layout&&!force&&uint32_t(now-last)<50)return;
 if(!animation)m.time=previous.time;
 if(!m.connected){char next[112];if(urlQR)snprintf(next,sizeof(next),"http://192.168.4.1/");else snprintf(next,sizeof(next),"WIFI:T:WPA;S:%s;P:%s;;",m.ssid,m.password);
  if(strcmp(next,payload)){strlcpy(payload,next,sizeof(payload));valid=qrcode_initText(&qr,qrModules,StyledQR::VERSION,ECC_QUARTILE,payload)==0;shown=false;}}
 bool full=!shown||m.connected!=wasConnected;
 bool swap=tft.getSwapBytes();tft.resetViewport();tft.setSwapBytes(true);
 for(int y=0;y<240;y+=8){if(!full){if(y<24&&!battery)continue;if(y>=24&&(!m.connected||y<136))continue;}
  WiFiTransferRaster::render({stripe,320,240,y,8},m,valid?&qr:nullptr);tft.pushImage(0,y,320,8,stripe);S3Board::pollEncoder();}
 tft.setSwapBytes(swap);previous=m;wasConnected=m.connected;wasURL=urlQR;shown=true;last=now;
}
}
#endif
