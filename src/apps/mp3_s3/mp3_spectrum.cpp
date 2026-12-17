#include "mp3_spectrum.h"
#include <math.h>
#include <algorithm>

namespace MP3Spectrum {
void Analyzer::begin(){
    constexpr double pi=3.14159265358979323846;
    for(unsigned i=0;i<N;++i)window[i]=int16_t((0.5-0.5*cos(2*pi*i/(N-1)))*32767);
    for(unsigned i=0;i<N/2;++i){cosine[i]=int16_t(cos(2*pi*i/N)*32767);sine[i]=int16_t(-sin(2*pi*i/N)*32767);}
    initialized=true;
}
void Analyzer::analyze(const int16_t* pcm,uint32_t hz,uint8_t levels[BANDS]){
    if(!initialized)begin();
    std::fill(levels,levels+BANDS,0);if(!hz)return;
    int32_t mean=0;for(unsigned i=0;i<N;++i)mean+=pcm[i];mean/=int(N);
    for(unsigned i=0;i<N;++i){unsigned rev=0,k=i;for(unsigned bit=0;bit<8;++bit){rev=(rev<<1)|(k&1);k>>=1;}
        real[rev]=int32_t(int64_t(int32_t(pcm[i])-mean)*window[i]/32768);imag[rev]=0;}
    for(unsigned size=2;size<=N;size*=2){const unsigned half=size/2,step=N/size;
        for(unsigned base=0;base<N;base+=size)for(unsigned j=0;j<half;++j){const unsigned a=base+j,b=a+half,t=j*step;
            const int32_t r=int32_t((int64_t(cosine[t])*real[b]-int64_t(sine[t])*imag[b])/32768);
            const int32_t im=int32_t((int64_t(cosine[t])*imag[b]+int64_t(sine[t])*real[b])/32768);
            const int32_t ar=real[a],ai=imag[a];real[a]=(ar+r)/2;imag[a]=(ai+im)/2;real[b]=(ar-r)/2;imag[b]=(ai-im)/2;
        }
    }
    const uint16_t edges[BANDS+1]={0,100,180,300,480,750,1150,1750,2700,4100,6200,9000,16000};
    for(unsigned band=0;band<BANDS;++band){uint64_t power=0;
        for(unsigned bin=1;bin<N/2;++bin){const uint32_t freq=uint64_t(bin)*hz/N;if(freq<edges[band]||freq>=edges[band+1])continue;
            power=std::max(power,uint64_t(int64_t(real[bin])*real[bin]+int64_t(imag[bin])*imag[bin]));}
        if(power>64){const float scaled=(10.0f*log10f(float(power))-18.0f)*4.2f;levels[band]=uint8_t(std::min(255.0f,std::max(0.0f,scaled)));}
    }
}
}
