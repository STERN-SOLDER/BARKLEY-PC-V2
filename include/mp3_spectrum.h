#pragma once
#include <stdint.h>
#include <stddef.h>

namespace MP3Spectrum {
constexpr unsigned N=256,BANDS=12;
                                                                              
struct Capture {
    int16_t samples[N]={};unsigned used=0,count=0;int32_t sum=0;
    uint32_t inputRate=0,rate=0;bool ready=false;
    void clear(){used=count=0;sum=0;ready=false;inputRate=rate=0;}
    void feed(int16_t left,int16_t right,uint32_t hz){
        if(ready)return;
        if(hz!=inputRate){clear();inputRate=hz;}
        const unsigned factor=hz>=32000?2:1;
        sum+=(int32_t(left)+right)/2;
        if(++count==factor){samples[used++]=int16_t(sum/int(factor));sum=0;count=0;}
        if(used==N){rate=hz/factor;ready=true;}
    }
    bool take(int16_t* out,uint32_t& hz){
        if(!ready)return false;
        for(unsigned i=0;i<N;++i)out[i]=samples[i];
        hz=rate;clear();return true;
    }
};
class Analyzer {
    int16_t window[N]={},cosine[N/2]={},sine[N/2]={};
    int32_t real[N]={},imag[N]={};bool initialized=false;
public:
    void begin();
    void analyze(const int16_t* pcm,uint32_t hz,uint8_t levels[BANDS]);
};
struct Envelope {
    uint8_t level[BANDS]={},peak[BANDS]={};uint32_t hold[BANDS]={};
    void step(const uint8_t target[BANDS],uint32_t now){
        for(unsigned i=0;i<BANDS;++i){
            level[i]=target[i]>=level[i]?target[i]:uint8_t(level[i]>14?(level[i]-14>target[i]?level[i]-14:target[i]):target[i]);
            if(level[i]>=peak[i]){peak[i]=level[i];hold[i]=now+500;}
            else if(int32_t(now-hold[i])>=0)peak[i]=peak[i]>8?peak[i]-8:0;
        }
    }
};
}
