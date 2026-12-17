#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
namespace VideoAVI {
constexpr uint32_t MAX_FILE=512u*1024*1024,MAX_FRAMES=108000,MAX_CHUNKS=216000,MAX_JPEG=131072;
struct IO {virtual ~IO(){}virtual uint32_t size()const=0;virtual bool readAt(uint32_t at,void* out,size_t n)=0;};
struct Chunk {uint32_t offset,bytes,start;};
using Allocate=void*(*)(size_t);using Release=void(*)(void*);using Progress=bool(*)(uint8_t);
inline uint16_t u16(const uint8_t* p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
inline uint32_t u32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline uint32_t tag(const char* s){return u32(reinterpret_cast<const uint8_t*>(s));}
class Movie {
 IO* io=nullptr;Release release=nullptr;Chunk* video=nullptr;Chunk* audio=nullptr;
 uint32_t movi=0,end=0,videoTag=0,audioTag=0,advertised=0,streams=0;
 uint32_t vcount=0,acount=0,vcap=0,acap=0;Progress progress=nullptr;uint32_t visits=0;
 bool fail(const char* p){problem=p;return false;}
 bool read(uint32_t pos,void* out,size_t n){return io&&uint64_t(pos)+n<=io->size()&&io->readAt(pos,out,n);}
 bool stream(uint32_t at,uint32_t limit,unsigned number){
  uint8_t sh[56]={},sf[40]={};bool haveH=false,haveF=false;
  while(at<limit){uint8_t h[8];if(limit-at<8||!read(at,h,8))return fail("Truncated stream header");uint32_t n=u32(h+4);if(uint64_t(at)+8+n+(n&1)>limit)return fail("Invalid stream chunk size");
   if(u32(h)==tag("strh")){if(n<48||!read(at+8,sh,n<56?n:56))return fail("Invalid AVI stream");haveH=true;}
   if(u32(h)==tag("strf")){if(n<16||!read(at+8,sf,n<40?n:40))return fail("Invalid AVI format");haveF=true;}
   at+=8+n+(n&1);
  }
  if(!haveH||!haveF||number>9)return fail("Missing AVI stream format");
  uint32_t id=uint32_t('0')|uint32_t('0'+number)<<8;
  if(u32(sh)==tag("vids")){
   if(videoTag||u32(sh+4)!=tag("MJPG")||u32(sf+16)!=tag("MJPG")||u32(sf)<40)return fail("Use the Video converter: MJPEG required");
   width=u32(sf+4);height=u32(sf+8);scale=u32(sh+20);rate=u32(sh+24);advertised=u32(sh+32);videoTag=id|uint32_t('d')<<16|uint32_t('c')<<24;
   if(!width||width>320||!height||height>240||!scale||!rate||rate>uint64_t(scale)*30||uint64_t(rate)*1<scale||!advertised||advertised>MAX_FRAMES)return fail("Video dimensions / frame rate exceed limits");
  }else if(u32(sh)==tag("auds")){
   if(audioTag||u16(sf)!=1||u16(sf+2)!=1||u32(sf+4)!=22050||u16(sf+12)!=2||u16(sf+14)!=16||u32(sf+8)!=44100)return fail("Use converter: PCM16 mono22050Hz audio required");
   audioTag=id|uint32_t('w')<<16|uint32_t('b')<<24;
  }else return fail("Unsupported extra AVI stream");return true;
 }
 bool headers(uint32_t at,uint32_t limit){
  while(at<limit){uint8_t h[12];if(limit-at<8||!read(at,h,8))return fail("Truncated AVI header");uint32_t n=u32(h+4);if(uint64_t(at)+8+n+(n&1)>limit)return fail("Invalid AVI header size");
   if(u32(h)==tag("LIST")){if(n<4||!read(at+8,h+8,4))return fail("Invalid AVI list");if(u32(h+8)==tag("strl")){if(streams>=2||!stream(at+12,at+8+n,streams++))return false;}}
   at+=8+n+(n&1);
  }return true;
 }
 bool scan(uint32_t at,uint32_t limit,bool store,unsigned depth=0){
  if(depth>2)return fail("AVI nesting limit");
  while(at<limit){uint8_t h[12];if(limit-at<8||!read(at,h,8))return fail("Truncated movie chunk");uint32_t id=u32(h),n=u32(h+4);if(uint64_t(at)+8+n+(n&1)>limit)return fail("Movie chunk outside file");
   if(++visits>MAX_CHUNKS*2)return fail("AVI chunk limit exceeded");
   if(id==tag("LIST")){if(n<4||!read(at+8,h+8,4)||u32(h+8)!=tag("rec ")||!scan(at+12,at+8+n,store,depth+1))return fail("Unsupported movie list");}
   else if(id==videoTag){if(n){if(n>MAX_JPEG||vcount>=MAX_FRAMES||(store&&vcount>=vcap))return fail("Video frame exceeds limits");if(store)video[vcount]={at+8,n,vcount};++vcount;}}
   else if(audioTag&&id==audioTag){if(n){if((n&1)||acount>=MAX_CHUNKS||uint64_t(audioBytes)+n>MAX_FILE||(store&&acount>=acap))return fail("Invalid PCM chunk");if(store)audio[acount]={at+8,n,audioBytes};++acount;audioBytes+=n;}}
   else if(id!=tag("JUNK")&&id!=tag("idx1"))return fail("Unsupported movie chunk");
   at+=8+n+(n&1);
   if(progress&&(visits%64==0||at==end)){uint8_t p=uint8_t((store?50:0)+uint64_t(at-movi)*50/(end-movi));if(!progress(p))return fail("Video opening cancelled");}
  }return at==limit;
 }
public:
 const char* problem="";uint32_t width=0,height=0,rate=0,scale=0,audioBytes=0;
 ~Movie(){close();}Movie()=default;Movie(const Movie&)=delete;Movie& operator=(const Movie&)=delete;
 void close(){if(release){release(video);release(audio);}video=audio=nullptr;io=nullptr;release=nullptr;movi=end=videoTag=audioTag=advertised=streams=vcount=acount=vcap=acap=visits=0;width=height=rate=scale=audioBytes=0;progress=nullptr;problem="";}
 bool open(IO& input,Allocate alloc=malloc,Release freeMemory=free,Progress cb=nullptr){
  close();io=&input;release=freeMemory;progress=cb;uint8_t h[12];
  if(input.size()<12||input.size()>MAX_FILE||!read(0,h,12)||u32(h)!=tag("RIFF")||u32(h+8)!=tag("AVI ")||uint64_t(u32(h+4))+8!=input.size())return fail("Use converter: single RIFF AVI up to512MB required");
  uint32_t at=12,limit=input.size();bool hdrl=false;
  while(at<limit){if(limit-at<8||!read(at,h,8))return fail("Truncated RIFF");uint32_t n=u32(h+4);if(uint64_t(at)+8+n+(n&1)>limit)return fail("Invalid RIFF size");
   if(u32(h)==tag("LIST")){if(n<4||!read(at+8,h+8,4))return fail("Invalid RIFF list");if(u32(h+8)==tag("hdrl")){if(hdrl||n>1048576||!headers(at+12,at+8+n))return fail("Invalid AVI header list");hdrl=true;}else if(u32(h+8)==tag("movi")){if(movi)return fail("Multiple movie lists unsupported");movi=at+12;end=at+8+n;}}
   at+=8+n+(n&1);
  }
  if(!hdrl||!videoTag||movi>=end||!scan(movi,end,false)||!vcount||vcount!=advertised||(audioTag&&!audioBytes))return fail("Invalid / incomplete AVI movie");
  vcap=vcount;acap=acount;video=static_cast<Chunk*>(alloc(sizeof(Chunk)*vcap));if(acap)audio=static_cast<Chunk*>(alloc(sizeof(Chunk)*acap));if(!video||(acap&&!audio))return fail("Not enough PSRAM for video index");
  vcount=acount=audioBytes=visits=0;if(!scan(movi,end,true))return false;return true;
 }
 uint32_t frames()const{return vcount;}uint32_t durationMs()const{return rate?uint64_t(vcount)*scale*1000/rate:0;}
 uint32_t frameAt(uint32_t ms)const{uint64_t n=uint64_t(ms)*rate/(uint64_t(scale)*1000);return n<vcount?uint32_t(n):vcount-1;}
 bool frame(uint32_t i,uint8_t* out,size_t capacity,uint32_t& bytes){if(!video||i>=vcount||video[i].bytes>capacity)return fail("Frame buffer / index invalid");bytes=video[i].bytes;return read(video[i].offset,out,bytes)||fail("Cannot read video frame");}
 bool pcm(uint32_t offset,uint8_t* out,size_t capacity,size_t& bytes){
  bytes=0;if(offset>audioBytes||(offset&1)||(capacity&1))return fail("Invalid PCM position");
  while(bytes<capacity&&offset<audioBytes){uint32_t lo=0,hi=acount;while(lo+1<hi){uint32_t mid=lo+(hi-lo)/2;if(audio[mid].start<=offset)lo=mid;else hi=mid;}
   const auto& c=audio[lo];if(offset<c.start||offset>=c.start+c.bytes)return fail("Invalid PCM index");size_t n=c.bytes-(offset-c.start);if(n>capacity-bytes)n=capacity-bytes;
   if(!read(c.offset+offset-c.start,out+bytes,n))return fail("Cannot read audio");bytes+=n;offset+=n;
  }return true;
 }
};
}
