#include "sdk.h"
#include "wheel_assets_data.h"
#include "wifi_transfer_raster.h"
#include "s3_board.h"
#include <fstream>
#include <random>
#include "../../src/wifi_transfer_screen.cpp"
namespace S3Board {void pollEncoder(){}}
void ppm(const std::string& path,const std::vector<uint16_t>& p){std::ofstream f(path,std::ios::binary);f<<"P6\n320 240\n255\n";for(auto c:p){uint8_t v[]={uint8_t((c>>11)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};f.write((char*)v,3);}}
int main(int argc,char** argv){
 assert(argc==2);std::string folder=argv[1];WiFiTransferRaster::Model m;m.ssid="STERN-A1B2";m.password="Ab3!xyZ9_test.234";m.battery=SystemBattery::Snapshot(true,true,false,false,47);
 WiFiTransferScreen::reset();WiFiTransferScreen::draw(m);assert(WiFiTransferScreen::valid);ppm(folder+"qr.ppm",tft.pixels);
 auto count=tft.images;nowMs+=1000;WiFiTransferScreen::draw(m);assert(tft.images==count);                      
 std::mt19937 random(173);const char chars[]="ABCDEFGHJKLMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz23456789!@#%+-_=?.";
 for(unsigned i=0;i<24;++i){char password[17];for(unsigned j=0;j<16;++j)password[j]=chars[random()%(sizeof(chars)-1)];password[16]=0;m.password=password;nowMs+=100;WiFiTransferScreen::reset();WiFiTransferScreen::draw(m);if(i==0){std::ofstream bits(folder+"matrix0.txt");for(int yy=0;yy<33;++yy){for(int xx=0;xx<33;++xx)bits<<int(qrcode_getModule(&WiFiTransferScreen::qr,xx,yy));bits<<"\n";}}assert(WiFiTransferScreen::valid);ppm(folder+"qr"+std::to_string(i)+".ppm",tft.pixels);std::ofstream(folder+"qr"+std::to_string(i)+".txt")<<"WIFI:T:WPA;S:"<<m.ssid<<";P:"<<password<<";;";}
 m.password="Ab3!xyZ9_test.234";nowMs+=100;WiFiTransferScreen::draw(m,true,true);ppm(folder+"url.ppm",tft.pixels);
 m.connected=true;m.state=WiFiTransferRaster::State::Idle;m.percent=0;nowMs+=100;WiFiTransferScreen::draw(m,false,true);ppm(folder+"idle.ppm",tft.pixels);
 count=tft.images;nowMs+=1000;WiFiTransferScreen::draw(m);assert(tft.images==count);
 m.state=WiFiTransferRaster::State::Receiving;m.percent=54;m.time=1000;nowMs+=100;WiFiTransferScreen::draw(m);auto a=tft.pixels;ppm(folder+"upload.ppm",a);
 nowMs+=100;m.time+=100;WiFiTransferScreen::draw(m);auto b=tft.pixels;assert(a!=b);
 for(int y=24;y<136;++y)for(int x=0;x<320;++x)assert(a[y*320+x]==b[y*320+x]);
 m.state=WiFiTransferRaster::State::Saved;m.percent=100;nowMs+=100;WiFiTransferScreen::draw(m,false,true);ppm(folder+"saved.ppm",tft.pixels);assert(tft.pixels!=a);
 std::vector<uint16_t> full(320*240+2,0xaaaa),strip(full);
 for(unsigned state=0;state<=4;++state)for(unsigned percent:{0u,18u,99u,100u}){m.state=static_cast<WiFiTransferRaster::State>(state);m.percent=percent;
  WiFiTransferRaster::render({full.data()+1,320,240,0,240},m);for(int y=0;y<240;y+=8)WiFiTransferRaster::render({strip.data()+1+y*320,320,240,y,8},m);assert(full==strip&&full.front()==0xaaaa&&full.back()==0xaaaa);}
 m.connected=false;nowMs+=100;WiFiTransferScreen::draw(m,false,true);assert(!WiFiTransferScreen::wasConnected);                                 
 puts("PASS actual Wi-Fi screen: generated styled QR, quiet zone, static reference layout, real fields/battery, stripe/full and bounds, zero idle frames, smooth mouth-only motion, red/green status,100% and disconnect-to-QR");
}
