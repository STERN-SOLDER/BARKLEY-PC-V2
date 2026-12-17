#pragma once
#include <stdint.h>
#include <stddef.h>
#include <minimp3.h>

namespace MP3 {
struct Frame { int16_t left, right; };
struct Input { void* context; uint32_t size; bool (*read)(void*,uint32_t,uint8_t*,size_t); };
struct Header { uint32_t rate, bytes, samples; int channels; };
bool header(const uint8_t* p, Header& out);
class Engine {
public:
    bool open(Input input);
                                                                                      
    bool indexStep(unsigned frames=16);
    bool indexed() const { return indexReady; }
    bool playable() const { return anchorCount && !problem[0]; }
    uint8_t indexingPercent() const;
    const char* error() const { return problem; }
                                                                           
    uint64_t durationMs() const;
    uint64_t displayDurationMs() const;
    bool durationEstimated() const { return !indexReady && !durationHintFrames; }
                                                                  
    bool seek(uint64_t ms, uint32_t outputRate);
    size_t render(Frame* dest,size_t frames);                               
    bool ended() const { return eof && !pair; }
    uint64_t startMs() const { return seekBaseMs; }
private:
    struct Anchor { uint32_t offset, frame; } anchors[256];
    Input source={};
    uint8_t cache[4096], indexCache[1024], compressed[2048];
    uint32_t indexCacheStart=0,indexCacheBytes=0,durationHintFrames=0;
    uint32_t cacheStart=0,cacheBytes=0,scanPos=0,audioStart=0,audioEnd=0,totalFrames=0;
    Header format={}; unsigned anchorCount=0,stride=64;
    bool playbackReady=false,indexReady=false,started=false,eof=false,pair=false;
    char problem[64]={};
    mp3dec_t decoder={};
    int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    uint32_t decodePos=0,decodeFrame=0;
    uint64_t targetSample=0,frameSample=0;
    uint64_t seekBaseMs=0;
    int pcmCount=0,pcmPos=0,channels=2;
    unsigned budget=0;
    uint32_t outputHz=44100,phase=0;
    Frame previous={},current={};
    bool read(uint32_t offset,void* dest,size_t bytes);
    bool readIndex(uint32_t offset,void* dest,size_t bytes);
    bool fail(const char* message);
    void readDurationHint(const Header& frame);
    int sample(Frame& out);                                   
};
                                                                          
struct Ring {
    #ifndef BPC_MP3_RING_CAPACITY
#define BPC_MP3_RING_CAPACITY 4096
#endif
    static constexpr uint32_t CAPACITY=BPC_MP3_RING_CAPACITY;
    Frame frames[CAPACITY];uint32_t written=0,read=0;
    void clear(){written=read=0;}
    uint32_t size()const{return written-read;}
    uint32_t free()const{return CAPACITY-size();}
    size_t push(const Frame* data,size_t count);
    size_t pop(Frame* data,size_t count);
};
}
