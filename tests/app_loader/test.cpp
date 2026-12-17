#include <Arduino.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "app_loader.h"
#include "keypad.h"
#include "image_stream.h"
#include <fstream>
#include <iterator>
#include <cassert>
unsigned handoffs=0;KeypadMock Keypad;
using Bytes=std::vector<uint8_t>;
const char* appId="mp3_player";const char* appRole="STERN_MP3_PLAYER_V1";std::string binPath="/apps/mp3_player.bin",shaPath="/apps/mp3_player.sha256";
esp_partition_t shell{0x10000,0x400000,16},slot{0x410000,0x400000,17};Bytes installed,staging;unsigned begins=0,writes=0,cacheBytes=0,aborts=0,boots=0;bool writeFail=false,endFail=false;
const esp_partition_t* esp_ota_get_running_partition(){return &shell;}const esp_partition_t* esp_partition_find_first(int type,int subtype,const char* name){assert(type==0&&subtype==17&&!strcmp(name,"app1"));return &slot;}
esp_err_t esp_ota_get_partition_description(const esp_partition_t* p,esp_app_desc_t* d){if(p==&shell){*d={};strcpy(d->project_name,"STERN_SHELL_V1");return 0;}assert(p==&slot);if(installed.size()<288)return -1;memcpy(d,installed.data()+32,sizeof(*d));return 0;}
esp_err_t esp_partition_read(const esp_partition_t* p,uint32_t off,void* out,size_t n){assert(p==&slot);cacheBytes+=n;if(off+n>installed.size())return -1;memcpy(out,installed.data()+off,n);return 0;}
esp_err_t esp_ota_begin(const esp_partition_t* p,size_t n,esp_ota_handle_t* h){assert(p==&slot&&n<=slot.size);++begins;staging.clear();*h=7;return 0;}
esp_err_t esp_ota_write(esp_ota_handle_t h,const void* p,size_t n){assert(h==7);++writes;if(writeFail)return -1;auto a=static_cast<const uint8_t*>(p);staging.insert(staging.end(),a,a+n);return 0;}
esp_err_t esp_ota_end(esp_ota_handle_t h){assert(h==7);if(endFail)return -1;auto reads=LoaderMock::sdReads,bytes=LoaderMock::sdBytes,seeks=LoaderMock::sdSeeks;uint8_t sdkScratch[256];File f;f.bytes=staging;assert(ImageStream::verify(f,staging[1],nullptr,nullptr,sdkScratch,sizeof(sdkScratch)));LoaderMock::sdReads=reads;LoaderMock::sdBytes=bytes;LoaderMock::sdSeeks=seeks;installed=staging;return 0;}
esp_err_t esp_ota_abort(esp_ota_handle_t h){assert(h==7);++aborts;return 0;}esp_err_t esp_ota_set_boot_partition(const esp_partition_t* p){assert(p==&slot);++boots;return 0;}
void setHash(const Bytes& b){uint8_t digest[32];SHA256(b.data(),b.size(),digest);char text[65];for(int i=0;i<32;++i)snprintf(text+i*2,3,"%02x",digest[i]);LoaderMock::files[shaPath]={text,text+64};}
unsigned percent=0;std::string phase;void progress(const char* p,uint8_t n){assert(IOMemory::internalActive==1);assert(n<=100);if(phase==p)assert(n>=percent);else phase=p;percent=n;}
bool launch(){char error[150];phase="";try{return AppLoader::launch(appId,appRole,error,sizeof(error),progress);}catch(Restarted&){return true;}}
int main(int argc,char** argv){assert(argc==4);appId=argv[2];appRole=argv[3];binPath=std::string("/apps/")+appId+".bin";shaPath=std::string("/apps/")+appId+".sha256";std::ifstream f(argv[1],std::ios::binary);Bytes binary{std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};assert(binary.size()>100000);LoaderMock::files[binPath]=binary;setHash(binary);
 IOMemory::fail=true;assert(!launch()&&begins==0&&boots==0&&IOMemory::active==0);IOMemory::fail=false;
 assert(launch()&&begins==1&&boots==1&&installed==binary&&cacheBytes==0);assert(LoaderMock::sdBytes<binary.size()+1024&&LoaderMock::sdSeeks<8&&waits==0);                                                      
 LoaderMock::sdBytes=LoaderMock::sdReads=0;cacheBytes=0;assert(launch()&&begins==1&&boots==2&&cacheBytes==binary.size()&&LoaderMock::sdBytes<binary.size()+1024);
 installed[400]^=1;cacheBytes=0;assert(launch()&&begins==2&&installed==binary);                                                    
 auto original=LoaderMock::files[binPath];auto oldBegins=begins;
 for(size_t off:{size_t(12),size_t(80),size_t(400),binary.size()-1}){auto bad=original;bad[off]^=1;LoaderMock::files[binPath]=bad;setHash(bad);assert(!launch()&&begins==oldBegins);}                                                                     
 LoaderMock::files[binPath]=original;setHash(original);LoaderMock::files[shaPath][0]^=1;assert(!launch()&&begins==oldBegins);setHash(original);
 installed.clear();writeFail=true;assert(!launch()&&aborts==1);writeFail=false;endFail=true;auto oldBoots=boots;assert(!launch()&&boots==oldBoots);endFail=false;
                                                                                     
 installed.clear();IOMemory::failPSRAM=true;IOMemory::maxInternal=4096;LoaderMock::sdBytes=0;
 assert(launch()&&installed==binary&&LoaderMock::sdBytes>=binary.size()*2&&IOMemory::active==0);IOMemory::failPSRAM=false;IOMemory::maxInternal=32768;
 assert(IOMemory::active==0&&IOMemory::peak==2&&IOMemory::internalPeak==1&&handoffs==boots);
 printf("PASS actual AppLoader %s: real BIN, one SD verification pass,32KiB writes/no per-block sleep, cached fast launch without erase, full cached corruption check, chip/role/internal+external SHA rejection, abort/end failure never selects app1; app0 untouched\n",appId);}
