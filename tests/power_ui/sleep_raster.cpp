#include "sleep_raster.h"
#include "sleep_assets_data.h"
#include "wheel_assets_data.h"
#include <vector>
#include <cassert>
#include <fstream>
#include <string>
#include <iostream>
void ppm(const std::string& p,const uint16_t* v){std::ofstream f(p,std::ios::binary);f<<"P6\n320 240\n255\n";for(int i=0;i<320*240;++i){auto c=v[i];unsigned char rgb[]={uint8_t((c>>11)*255/31),uint8_t((c>>5&63)*255/63),uint8_t((c&31)*255/31)};f.write((char*)rgb,3);}}
int main(int argc,char** argv){
 std::vector<uint16_t> reference(320*240);
 for(int y=0;y<240;++y)SleepAssets::reference.decode(y,reference.data()+y*320);
 SleepRaster::Model m;m.battery=SystemBattery::Snapshot(true,true,false,false,90);
 std::vector<uint16_t> all(320*240+2,0xabcd),stripe(320*240+2,0xabcd);
 for(unsigned ms:{0,125,500,1250,2466,2500,9000}){m.elapsed=ms;SleepRaster::render({all.data()+1,320,240,0,240},m);
  for(int y=0;y<240;y+=8)SleepRaster::render({stripe.data()+1+y*320,320,240,y,8},m);
  assert(all==stripe&&all.front()==0xabcd&&all.back()==0xabcd);
  for(int y=24;y<174;++y)for(int x=0;x<320;++x)assert(all[1+y*320+x]==reference[y*320+x]);                                            
  for(int y=190;y<222;++y)for(int x=123;x<320;++x)if(SleepAssets::catFront[(y-174)*320+x]==255)assert(all[1+y*320+x]==reference[y*320+x]);
  if(ms==0){for(int i=0;i<18;++i){uint16_t c=all[1+205*320+10+i*13];assert((c>>11)==(c&31));}}
  if(argc>1)ppm(std::string(argv[1])+"sleep_"+std::to_string(ms)+".ppm",all.data()+1);
 }
                                                                                 
 for(int x=0;x<320;++x)for(unsigned ms=0;ms<2500;ms+=33){auto a=SleepRaster::rainbow(x,ms),b=SleepRaster::rainbow(x,ms+1);assert(abs(int(a>>11)-int(b>>11))<=1&&abs(int(a>>5&63)-int(b>>5&63))<=1&&abs(int(a&31)-int(b&31))<=1);}
 if(argc>1)for(unsigned i=0;i<=76;++i){m.elapsed=std::min(i*33u,2500u);SleepRaster::render({all.data()+1,320,240,0,240},m);char n[32];snprintf(n,sizeof(n),"frame%03u.ppm",i);ppm(std::string(argv[1])+n,all.data()+1);}
 std::cout<<"PASS exact sleep reference static pixels; cat over every opaque progress pixel; guarded full/stripe equality; grey0 and slow interpolated hue without palette jumps\n";
}
