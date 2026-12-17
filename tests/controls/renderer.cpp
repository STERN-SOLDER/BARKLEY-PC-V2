#include "sdk.h"
#include "wheel_assets_data.h"
#include "music_assets.h"
#include "music_launch_raster.h"
#include "music_launch.h"
#include "keyboard_guide.h"
#include "keyboard_guide_data.h"
#include "s3_board.h"
#include <fstream>
namespace S3Board {PowerStatus power_;const PowerStatus& power(){return power_;}void pollEncoder(){}}
namespace SystemUI {bool launch=false,list=false;unsigned polls=0;void poll(){++polls;}void launchScreen(bool on){launch=on;}void listMode(bool on){list=on;}void invalidate(){}}
static bool grey(uint16_t c){int r=c>>11,g=c>>5&63,b=c&31;return r==b&&abs(g-r*2)<=1;}
static void ppm(const char* path,const std::vector<uint16_t>& p){std::ofstream f(path,std::ios::binary);f<<"P6\n320 240\n255\n";for(auto c:p){unsigned char v[]={uint8_t((c>>11)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};f.write((char*)v,3);}}
int main(int argc,char** argv){
 std::vector<uint16_t> reference(320*240);
 for(int y=0;y<240;++y)MusicAssets::reference.decode(y,reference.data()+y*320);
 MusicLaunchRaster::Model m;m.battery=SystemBattery::Snapshot(true,true,false,false,47);
 std::vector<uint16_t> full(320*240+2,0xabcd),stripes(full),zero;
 for(unsigned percent:{0,1,18,50,99,100}){m.percent=percent;m.elapsed=1700;MusicLaunchRaster::render({full.data()+1,320,240,0,240},m);
  for(int y=0;y<240;y+=8)MusicLaunchRaster::render({stripes.data()+1+y*320,320,240,y,8},m);
  assert(full==stripes&&full.front()==0xabcd&&full.back()==0xabcd);
  if(percent==0)zero=full;
  for(int y=24;y<176;++y)for(int x=0;x<320;++x)assert(full[1+y*320+x]==reference[y*320+x]);
  for(int i=0;i<10;++i){int x=(i*320+11)/22+5;auto c=full[1+212*320+x];if(percent==0)assert(grey(c));if(percent==100)assert(!grey(c));}
  for(int y=190;y<232;++y)for(int x=0;x<320;++x)if(MusicAssets::catFront[(y-190)*320+x]==255)assert(full[1+y*320+x]==reference[y*320+x]);
 }
 m.percent=0;m.elapsed=0;MusicLaunchRaster::render({full.data()+1,320,240,0,240},m);assert(full==zero);                                           
 for(int x=0;x<320;++x){auto a=SleepRaster::rainbow(x,1000),b=SleepRaster::rainbow(x,1033);assert(abs(int(a>>11)-int(b>>11))<=1&&abs(int(a>>5&63)-int(b>>5&63))<=2&&abs(int(a&31)-int(b&31))<=1);}
 assert(MusicLaunchRaster::milestone("Checking SD file",100)==40&&MusicLaunchRaster::milestone("Checking app slot",100)==80&&MusicLaunchRaster::milestone("Installing to app1",100)==98&&MusicLaunchRaster::milestone("Starting application",100)==100);
 MusicLaunch::begin();assert(MusicLaunch::active()&&SystemUI::launch&&tft.images==30);auto initial=tft.pixels;
 for(int i=0;i<10;++i){nowMs+=40;MusicLaunch::progress("Checking SD file",i*10);}auto partial=tft.pixels;assert(partial!=initial);
 auto count=tft.images;MusicLaunch::progress("Checking SD file",0);assert(tft.images==count);                                       
 S3Board::power_.state=S3Board::BatteryState::Valid;S3Board::power_.percent=66;++S3Board::power_.revision;nowMs+=40;MusicLaunch::progress("Checking app slot",0);
 for(int y=24;y<176;++y)for(int x=0;x<320;++x)assert(tft.pixels[y*320+x]==initial[y*320+x]);
 nowMs+=40;MusicLaunch::progress("Starting application",100);if(argc>1)ppm(argv[1],tft.pixels);
 MusicLaunch::end();assert(!MusicLaunch::active()&&!SystemUI::launch);for(auto c:tft.pixels)assert(c==0);count=tft.images;MusicLaunch::progress("Starting application",100);assert(tft.images==count);
 KeyboardGuide::begin();assert(SystemUI::list);KeyboardGuide::poll();initial=tft.pixels;
 BPCInput::Event e;e.kind=BPCInput::Kind::Press;e.source=BPCInput::Source::Matrix;e.sw=6;e.key=KEY_CHAR;e.text='8';assert(!KeyboardGuide::input(e));
 for(int i=0;i<35;++i){nowMs+=30;KeyboardGuide::poll();}assert(tft.pixels!=initial);
 for(int i=0;i<200;++i)KeyboardGuide::input(e);for(int i=0;i<50;++i){nowMs+=30;KeyboardGuide::poll();}
 uint8_t firstVisibleRow[160];
 KeyboardGuideAssets::pixels.decode(KeyboardGuideAssets::HEIGHT-204,firstVisibleRow);
 assert(tft.pixels[24*320]==KeyboardGuideAssets::palette[firstVisibleRow[0]>>4]);
 e.source=BPCInput::Source::Encoder;e.sw=255;e.key=KEY_UP;for(int i=0;i<200;++i)KeyboardGuide::input(e);for(int i=0;i<50;++i){nowMs+=30;KeyboardGuide::poll();}assert(tft.pixels==initial);
 count=tft.images;nowMs+=1000;KeyboardGuide::poll();assert(tft.images==count);e.key=KEY_ESC;assert(KeyboardGuide::input(e));KeyboardGuide::close();assert(!SystemUI::list);
 puts("PASS actual Music/guide services: exact static reference, clipped stripe/full equality, gray0/rainbow100, slow hue, foreground cat, real battery/milestones, monotonic/throttled callbacks, shutdown/error restoration; guide S/X numeric layer, encoder, clamp, back and no idle drawing");
}
