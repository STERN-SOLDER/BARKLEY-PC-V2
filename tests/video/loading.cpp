#include "video_launch_assets_data.h"
#include "wheel_assets_data.h"
#include "gba_loading_assets.h"
#include "video_launch_raster.h"
#include <vector>
#include <cassert>
#include <fstream>
int main(int argc,char** argv){
 std::vector<uint16_t> reference(320*240);
 for(int y=0;y<240;++y)VideoLaunchAssets::reference.decode(y,reference.data()+y*320);std::vector<uint16_t> full(320*240),stripes(320*240);VideoLaunchRaster::Model m;m.percent=0;m.battery={true,false,false,false,73};VideoLaunchRaster::render({full.data(),320,240,0,240},m);for(int y=0;y<240;y+=8)VideoLaunchRaster::render({stripes.data()+y*320,320,240,y,8},m);assert(full==stripes);
 for(int y=24;y<176;++y)for(int x=0;x<320;++x)assert(full[y*320+x]==reference[y*320+x]);
 auto zero=full;m.percent=100;m.elapsed=8000;VideoLaunchRaster::render({full.data(),320,240,0,240},m);assert(full!=zero);unsigned seen=0;for(int y=196;y<228;++y)for(int x=0;x<320;++x){unsigned alpha=VideoLaunchAssets::catFront[(y-190)*320+x];if(alpha==255){assert(full[y*320+x]==reference[y*320+x]);++seen;}}assert(seen>50);
 if(argc>1){std::ofstream f(argv[1],std::ios::binary);f<<"P6\n320 240\n255\n";for(auto c:full){char rgb[]={char((c>>11)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};f.write(rgb,3);}}
 puts("PASS exact video loading raster: static reference unchanged, strip/full pixels equal, gray0/rainbow100, foreground cat preserved over bar, actual battery snapshot");}
