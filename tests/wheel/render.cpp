#include "wheel_raster.h"
#include "wheel_assets_data.h"
#include "wheel_menu.h"
#include "system_status.h"
#include <vector>
#include <cassert>
#include <fstream>
#include <iostream>
namespace WheelMenu{void begin(){}void drawPrepared(const WheelRaster::Model&,int,int,int,int){}}
static void status(std::vector<uint16_t>& pixels){uint16_t battery[SystemBattery::W*SystemBattery::H],bar[SystemStatus::W*SystemStatus::H];SystemBattery::render(battery,{true,true,false,false,90},0xfe60,1000);SystemStatus::render(bar,0xfe60,battery,false,true,true,false,0,false,"20:30",1000);for(int y=0;y<SystemStatus::H;++y)for(int x=0;x<SystemStatus::W;++x)pixels[(y+2)*320+x+1]=bar[y*SystemStatus::W+x];}
static void ppm(const char* path,const std::vector<uint16_t>& p,int w,int h){std::ofstream f(path,std::ios::binary);f<<"P6\n"<<w<<" "<<h<<"\n255\n";for(auto c:p){unsigned char b[]={static_cast<unsigned char>(((c>>11)&31)*255/31),static_cast<unsigned char>(((c>>5)&63)*255/63),static_cast<unsigned char>((c&31)*255/31)};f.write((char*)b,3);}}
int main(int argc,char** argv){assert(argc>1);WheelRaster::Model m;m.count=5;m.slots=9;m.state.reset(2);m.state.railTarget=0;const char* labels[]={"TERMINAL","MUSIC","HELP","FILES","PREFERENCE"};for(int i=0;i<9;++i){m.offsets[i]=i-4;m.indices[i]=(i+3)%5;strcpy(m.labels[i],labels[m.indices[i]]);}std::vector<uint16_t> pixels(320*240);WheelRaster::render({pixels.data()+24*320,320,216,0,216},m);status(pixels);ppm(argv[1],pixels,320,240);
 if(argc>2){for(int frame=0;frame<56;++frame){if(frame==8)m.state.step(1,5);if(frame==34)m.state.step(-1,5);if((frame>=8&&frame<28)||(frame>=34&&frame<54))m.state.animate();for(int i=0;i<9;++i){m.indices[i]=(m.state.cursor+m.offsets[i]+40)%5;strcpy(m.labels[i],labels[m.indices[i]]);}WheelRaster::render({pixels.data()+24*320,320,216,0,216},m);char name[512];snprintf(name,sizeof(name),"%s/frame%03d.ppm",argv[2],frame);ppm(name,pixels,320,240);}}
                                                                                   
 ClassicList::State s;s.reset(4);s.step(1,5);assert(s.cursor==0&&s.railTarget==5&&s.position==-1);for(int i=0;i<70;++i)s.animate();assert(!s.moving());s.step(-1,5);assert(s.cursor==4&&s.railTarget==4);for(int i=0;i<70;++i)s.animate();assert(!s.moving());
                                                                         
 std::vector<uint16_t> whole(320*216+2),stripes(320*216+2);whole[0]=whole.back()=stripes[0]=stripes.back()=0x1234;
 for(int h:{144,187,216})for(int count:{1,2,5,64})for(float fraction:{0.f,.25f,.75f}){m.count=count;m.state.position=m.state.cursor-fraction;WheelRaster::render({whole.data()+1,320,h,0,h},m);for(int y=0;y<h;y+=8){int n=std::min(8,h-y);WheelRaster::render({stripes.data()+1+y*320,320,h,y,n},m);}assert(std::equal(whole.begin()+1,whole.begin()+1+320*h,stripes.begin()+1));assert(whole[0]==0x1234&&whole.back()==0x1234&&stripes[0]==0x1234&&stripes.back()==0x1234);}
 memset(m.labels[0],'W',127);m.labels[0][127]=0;m.offsets[0]=0;m.slots=1;WheelRaster::render({whole.data()+1,320,216,0,216},m);assert(whole.front()==0x1234&&whole.back()==0x1234);
 std::cout<<"PASS production raster: continuous wrap/rail, native font/art, full/stripe equivalence, guarded bounds across sizes/counts/fractions\n";
}
