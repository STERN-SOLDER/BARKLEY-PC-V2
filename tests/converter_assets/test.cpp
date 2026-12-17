#include "converter_assets.h"
#include <vector>
#include <fstream>
#include <iterator>
#include <cassert>
#include <cstring>
#include <cstdio>
std::vector<uint8_t> flash;
unsigned yields=0;
void cooperate(){++yields;}
int main(int argc,char** argv){
 assert(argc>=2);std::ifstream file(argv[1],std::ios::binary);flash={std::istreambuf_iterator<char>(file),{}};
 const char* mode=argc==3?argv[2]:"ok";
 if(!strcmp(mode,"header"))flash[0]^=1;
 if(!strcmp(mode,"bounds"))memset(flash.data()+16+24,0xff,4);
 if(!strcmp(mode,"digest"))flash[4096]^=1;
 ConverterAssets::Asset asset;
 if(!strcmp(mode,"header")||!strcmp(mode,"bounds")){assert(!ConverterAssets::find("ffmpeg.js",asset));return 0;}
 assert(!ConverterAssets::find("../../private",asset));
 uint8_t block[4096];
 for(const char* name:{"ffmpeg.js","814.ffmpeg.js","ffmpeg-core.js","ffmpeg-core.wasm"}){
  assert(ConverterAssets::find(name,asset));bool ok=ConverterAssets::verify(asset,block,sizeof(block),cooperate);
  if(!strcmp(mode,"digest")){assert(!ok);return 0;}assert(ok);
  assert(ConverterAssets::read(asset,0,block,2)&&block[0]==0x1f&&block[1]==0x8b);
  assert(!ConverterAssets::read(asset,asset.bytes,block,1));
  auto invalid=asset;++invalid.offset;assert(!ConverterAssets::verify(invalid,block,sizeof(block),cooperate));
 }
 assert(yields>2000);
 puts("PASS production flash converter: four pinned gzip assets, cooperative SHA checks, exact partition/map, descriptor/read bounds, corrupt header/digest rejection and fixed route lookup");
}
