#include "video/avi.h"
#include "video/audio.h"
#include <vector>
#include <fstream>
#include <cassert>
#include <cstdio>
struct Memory:VideoAVI::IO {std::vector<uint8_t> b;bool fault=false;uint32_t size()const override{return b.size();}bool readAt(uint32_t p,void* out,size_t n)override{if(fault||uint64_t(p)+n>b.size())return false;memcpy(out,b.data()+p,n);return true;}};
std::vector<uint8_t> load(const char* p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
size_t live=0,allocs=0;int failAt=-1;
void* alloc(size_t n){if(int(allocs++)==failAt)return nullptr;void* p=malloc(n);if(p)++live;return p;}void release(void* p){if(p){assert(live);--live;free(p);}}
unsigned last=0;bool progress(uint8_t p){assert(p>=last&&p<=100);last=p;return true;}bool cancel(uint8_t){return false;}
int main(int argc,char** argv){assert(argc==4);Memory f;f.b=load(argv[1]);VideoAVI::Movie m;
 assert(m.open(f,alloc,release,progress));assert(last==100&&m.width==320&&m.height==240&&m.frames()==180&&m.durationMs()==12000&&m.audioBytes>500000);
 auto pcm=load(argv[2]);assert(m.audioBytes==pcm.size());std::vector<uint8_t> actual(pcm.size());size_t n=0;assert(m.pcm(0,actual.data(),actual.size(),n)&&n==actual.size()&&actual==pcm);
 for(uint32_t at:{0u,2u,12346u,uint32_t(pcm.size()-4)}){uint8_t tail[1000];assert(m.pcm(at,tail,sizeof(tail),n));assert(!memcmp(tail,pcm.data()+at,n));}
 std::vector<uint8_t> jpeg(VideoAVI::MAX_JPEG);uint32_t bytes=0;for(uint32_t i:{0u,88u,179u}){assert(m.frame(i,jpeg.data(),jpeg.size(),bytes)&&jpeg[0]==255&&jpeg[1]==216&&jpeg[bytes-2]==255&&jpeg[bytes-1]==217);}assert(!m.frame(180,jpeg.data(),jpeg.size(),bytes));
 assert(m.frameAt(0)==0&&m.frameAt(6000)==90&&m.frameAt(12000)==179);f.fault=true;assert(!m.frame(0,jpeg.data(),jpeg.size(),bytes));f.fault=false;m.close();assert(!live);
 for(int failure=0;failure<2;++failure){allocs=0;failAt=failure;assert(!m.open(f,alloc,release));m.close();assert(!live);}failAt=-1;assert(!m.open(f,alloc,release,cancel));m.close();assert(!live);
 auto saved=f.b;for(size_t pos:{0u,4u,8u,100u}){f.b=saved;f.b[pos]^=0x7f;bool ok=m.open(f,alloc,release);if(pos<12)assert(!ok);m.close();assert(!live);}f.b=saved;f.b.resize(f.b.size()-2);assert(!m.open(f,alloc,release));m.close();
 Memory silent;silent.b=load(argv[3]);assert(m.open(silent,alloc,release)&&m.audioBytes==0&&m.frames()==20);m.close();assert(!live);
 uint8_t storage[32];VideoAudio::Ring ring;ring.attach(storage,sizeof(storage));ring.volume(100);int16_t samples[]={-32768,-1000,0,1000,32767};uint8_t output[40];assert(ring.push(reinterpret_cast<uint8_t*>(samples),sizeof(samples)));assert(ring.read(output,sizeof(output),false)==40&&!ring.underrun());for(int i=0;i<5;++i)for(int j=0;j<4;++j){int16_t value;memcpy(&value,output+i*8+j*2,2);assert(value==samples[i]);}
 assert(!ring.push(reinterpret_cast<uint8_t*>(samples),33));ring.read(output,8,false);assert(ring.underrun());ring.reset();assert(!ring.underrun()&&ring.used()==0);ring.read(output,8,true);assert(!ring.underrun());ring.volume(0);assert(ring.push(reinterpret_cast<uint8_t*>(samples),10));ring.read(output,40,false);for(auto b:output)assert(!b);
 puts("PASS real FFmpeg AVI: MJPEG frames/random seek, bit-exact PCM audio and random reads, silent clip, RIFF/header/read/allocator/cancel failures; stereo2x ring resampling, gain/mute/EOF/underrun/reset");}
