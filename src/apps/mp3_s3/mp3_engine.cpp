#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "mp3_engine.h"
#include <string.h>
#include <stdio.h>
#include <algorithm>
namespace MP3 {
bool header(const uint8_t* p,Header& h) {
    if(p[0]!=0xff || (p[1]&0xe0)!=0xe0 || ((p[1]>>1)&3)!=1)return false;
    const int version=(p[1]>>3)&3,rate=(p[2]>>2)&3,bit=p[2]>>4;
    if(version==1||rate==3||!bit||bit==15)return false;
    static const uint16_t high[]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320};
    static const uint16_t low[]={0,8,16,24,32,40,48,56,64,80,96,112,128,144,160};
    static const uint32_t rates[]={44100,48000,32000};
    h.rate=rates[rate]>>(version==3?0:version==2?1:2);
    h.samples=version==3?1152:576;h.channels=(p[3]>>6)==3?1:2;
    h.bytes=(version==3?144000UL:72000UL)*(version==3?high[bit]:low[bit])/h.rate+((p[2]>>1)&1);
    return h.bytes>=24 && h.bytes<=2048;
}
bool Engine::fail(const char* s){snprintf(problem,sizeof(problem),"%s",s);eof=true;pair=false;return false;}
bool Engine::read(uint32_t offset,void* dest,size_t bytes) {
    if(offset>source.size || bytes>source.size-offset)return false;
    auto* out=(uint8_t*)dest;
    while(bytes) {
        if(!cacheBytes || offset<cacheStart || offset-cacheStart>=cacheBytes) {
            cacheStart=offset;cacheBytes=std::min(uint32_t(sizeof(cache)),source.size-offset);
            if(!cacheBytes||!source.read(source.context,offset,cache,cacheBytes)){cacheBytes=0;return false;}
        }
        const size_t n=std::min(bytes,size_t(cacheBytes-(offset-cacheStart)));
        memcpy(out,cache+offset-cacheStart,n);out+=n;offset+=n;bytes-=n;
    }return true;
}
bool Engine::readIndex(uint32_t offset,void* dest,size_t bytes) {
    if(offset>source.size || bytes>source.size-offset)return false;
    auto* out=(uint8_t*)dest;
    while(bytes) {
        if(!indexCacheBytes || offset<indexCacheStart || offset-indexCacheStart>=indexCacheBytes) {
            indexCacheStart=offset;indexCacheBytes=std::min(uint32_t(sizeof(indexCache)),source.size-offset);
            if(!indexCacheBytes||!source.read(source.context,offset,indexCache,indexCacheBytes)){indexCacheBytes=0;return false;}
        }
        const size_t n=std::min(bytes,size_t(indexCacheBytes-(offset-indexCacheStart)));
        memcpy(out,indexCache+offset-indexCacheStart,n);out+=n;offset+=n;bytes-=n;
    }return true;
}
bool Engine::open(Input in) {
    source=in;durationHintFrames=0;cacheBytes=indexCacheBytes=0;problem[0]=0;playbackReady=indexReady=started=eof=pair=false;
    format={};scanPos=audioStart=totalFrames=0;audioEnd=in.size;anchorCount=0;stride=64;
    uint8_t tag[10];if(in.size<4||!in.read)return fail("Empty MP3 file");
    if(in.size>=10) {
        if(!read(0,tag,10))return fail("Cannot read SD file");
        if(!memcmp(tag,"ID3",3)) {
            if(tag[3]<2||tag[3]>4 || (tag[6]|tag[7]|tag[8]|tag[9])&0x80)return fail("Invalid ID3 tag");
            const uint32_t n=(uint32_t(tag[6])<<21)|(uint32_t(tag[7])<<14)|(uint32_t(tag[8])<<7)|tag[9];
            const uint64_t skip=10ULL+n+(tag[3]==4&&(tag[5]&16)?10:0);
            if(skip>=in.size)return fail("ID3 tag exceeds file");scanPos=skip;
        }
    }
    if(in.size>=128&&read(in.size-128,tag,3)&&!memcmp(tag,"TAG",3))audioEnd-=128;
    audioStart=scanPos;mp3dec_init(&decoder);return true;
}
bool Engine::indexStep(unsigned limit) {
    if(indexReady||problem[0])return false;
    for(unsigned work=0;work<limit;++work) {
        uint8_t p[8]={};Header h;
        if(scanPos>=audioEnd || audioEnd-scanPos<4)break;
        if(!readIndex(scanPos,p,std::min(uint32_t(sizeof(p)),audioEnd-scanPos)))return fail("SD read failed while indexing");
        if(!header(p,h)) {
            if(totalFrames && ((audioEnd-scanPos>=8&&!memcmp(p,"APETAGEX",8)) || p[0]==0))break;
            if(totalFrames)return fail("Damaged MP3 frame");
            if(scanPos-audioStart>65536)return fail("No MPEG Layer III audio");
            ++scanPos;continue;
        }
        if(h.bytes>audioEnd-scanPos) return fail("Truncated MP3 frame");
        if(!totalFrames) {
            uint8_t next[4];Header following;
            if(scanPos+h.bytes+4<=audioEnd && (!readIndex(scanPos+h.bytes,next,4)||!header(next,following)||following.rate!=h.rate)) {++scanPos;continue;}
            format=h;audioStart=scanPos;readDurationHint(h);
        } else if(h.rate!=format.rate||h.samples!=format.samples)return fail("Sample rate changes inside MP3");
        if(totalFrames%stride==0) {
            if(anchorCount==256){for(unsigned i=0;i<128;++i)anchors[i]=anchors[i*2];anchorCount=128;stride*=2;}
            if(totalFrames%stride==0)anchors[anchorCount++]={scanPos,totalFrames};
        }
        ++totalFrames;scanPos+=h.bytes;
        if(durationHintFrames&&totalFrames>durationHintFrames)durationHintFrames=0;
    }
                                                                              
    if(scanPos<audioEnd && audioEnd-scanPos>=4) {
        uint8_t p[8]={};if(!readIndex(scanPos,p,std::min(uint32_t(8),audioEnd-scanPos)))return fail("SD read failed");
        Header h;if(totalFrames&&!header(p,h)&&(p[0]==0||!memcmp(p,"APETAGEX",8)))audioEnd=scanPos;
    }
    if(scanPos>=audioEnd || audioEnd-scanPos<4) {
        if(!totalFrames)return fail("No MP3 audio found");
        audioEnd=scanPos;indexReady=true;
        if(!playbackReady)return seek(0,44100);
        return true;
    }
    if(!playbackReady&&playable())return seek(0,44100);
    return true;
}
uint8_t Engine::indexingPercent()const{
    if(indexReady)return 100;
    const uint32_t span=audioEnd-audioStart,done=scanPos>audioStart?scanPos-audioStart:0;
    return span?uint8_t(std::min<uint64_t>(100,uint64_t(done)*100/span)):0;
}
void Engine::readDurationHint(const Header& h){
                                                                                   
    uint8_t p[64]={};const size_t n=std::min(size_t(h.bytes),sizeof(p));
    if(!readIndex(audioStart,p,n))return;
    const bool mpeg1=((p[1]>>3)&3)==3,crc=!(p[1]&1);
    const unsigned off=4+(crc?2:0)+(mpeg1?(h.channels==1?17:32):(h.channels==1?9:17));
    if(off+12>n||(memcmp(p+off,"Xing",4)&&memcmp(p+off,"Info",4)))return;
    auto be=[](const uint8_t* q){return (uint32_t(q[0])<<24)|(uint32_t(q[1])<<16)|(uint32_t(q[2])<<8)|q[3];};
    const uint32_t flags=be(p+off+4),frames=be(p+off+8),available=audioEnd-audioStart;
    if(!(flags&1)||!frames||uint64_t(frames)+1>available/24)return;
    if(flags&2){
        if(off+16>n)return;const uint32_t bytes=be(p+off+12);
        const uint32_t delta=bytes>available?bytes-available:available-bytes;
        if(!bytes||delta>std::max(h.bytes,available/32))return;
    }
                                                                                             
    durationHintFrames=frames+1;
}
uint64_t Engine::durationMs()const{return format.rate?uint64_t(totalFrames)*format.samples*1000/format.rate:0;}
uint64_t Engine::displayDurationMs()const{
    if(!format.rate||!totalFrames)return 0;
    if(indexReady)return durationMs();
    if(durationHintFrames)return std::max(durationMs(),uint64_t(durationHintFrames)*format.samples*1000/format.rate);
    const uint32_t span=audioEnd-audioStart,done=scanPos-audioStart;
    const uint64_t count=done?std::min(uint64_t(span)/24,uint64_t(totalFrames)*span/done):totalFrames;
    return std::max(durationMs(),count*format.samples*1000/format.rate);
}
bool Engine::seek(uint64_t ms,uint32_t rate) {
    if(!playable()||!rate)return false;
    ms=std::min(ms,durationMs()?durationMs()-1:0);
    const uint64_t wanted=ms*format.rate/1000;
    targetSample=wanted;seekBaseMs=wanted*1000/format.rate;
    const uint32_t targetFrame=uint32_t(wanted/format.samples);
    const uint32_t warmup=format.rate/format.samples+2;
    const uint32_t before=targetFrame>warmup?targetFrame-warmup:0;
    Anchor point=anchors[0];for(unsigned i=1;i<anchorCount&&anchors[i].frame<=before;++i)point=anchors[i];
    decodePos=point.offset;decodeFrame=point.frame;pcmCount=pcmPos=0;cacheBytes=0;
    mp3dec_init(&decoder);outputHz=rate;phase=0;pair=started=eof=false;playbackReady=true;return true;
}
int Engine::sample(Frame& out) {
    for(;;) {
        if(pcmPos<pcmCount) {
            const uint64_t sampleNo=frameSample+pcmPos;
            out.left=pcm[pcmPos*channels];out.right=channels==1?out.left:pcm[pcmPos*channels+1];++pcmPos;
            if(sampleNo<targetSample)continue;
            return 1;
        }
                                                                                            
        if(!indexReady && decodePos>=scanPos){indexStep(4);if(problem[0])return -1;}
        if(decodePos>=audioEnd){eof=true;return -1;}
        if(!budget)return 0;--budget;
        uint8_t p[4];Header h;
        if(!read(decodePos,p,4)||!header(p,h)||h.bytes>audioEnd-decodePos||!read(decodePos,compressed,h.bytes)){fail("Cannot decode MP3 / SD removed?");return -1;}
        mp3dec_frame_info_t info={};
        const int count=mp3dec_decode_frame(&decoder,compressed,h.bytes,pcm,&info);
        frameSample=uint64_t(decodeFrame)*format.samples;++decodeFrame;decodePos+=h.bytes;
        if(info.frame_bytes!=int(h.bytes)||info.hz!=int(format.rate)||info.channels<1||info.channels>2){fail("Invalid MP3 audio data");return -1;}
        pcmPos=0;pcmCount=count;channels=info.channels;
    }
}
size_t Engine::render(Frame* out,size_t capacity) {
    if(!playbackReady||problem[0]||eof)return 0;
    budget=4;size_t n=0;
    while(n<capacity) {
        if(!started){const int r=sample(previous);if(r<=0)break;started=true;}
        if(!pair){const int r=sample(current);if(r<=0)break;pair=true;}
        while(phase>=outputHz) {
            Frame next;const int r=sample(next);
            if(r<=0){if(r<0)pair=false;return n;}
            phase-=outputHz;previous=current;current=next;
        }
        const int32_t fraction=uint64_t(phase)*32768/outputHz;
        out[n++]={int16_t(previous.left+((int32_t(current.left)-previous.left)*fraction>>15)),
                  int16_t(previous.right+((int32_t(current.right)-previous.right)*fraction>>15))};
        phase+=format.rate;
    }return n;
}
size_t Ring::push(const Frame* p,size_t n){n=std::min(n,size_t(free()));for(size_t i=0;i<n;++i)frames[(written+i)&(CAPACITY-1)]=p[i];written+=n;return n;}
size_t Ring::pop(Frame* p,size_t n){n=std::min(n,size_t(size()));for(size_t i=0;i<n;++i)p[i]=frames[(read+i)&(CAPACITY-1)];read+=n;return n;}
}
