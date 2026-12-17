#pragma once
#include <stdint.h>

class EncoderDecoder {
public:
    static bool validMode(uint8_t n){return n==1||n==2||n==4;}
    void reset(uint8_t ab){previous=ab&3;quarter=0;invalid=plus=minus=edgeA=edgeB=0;}
    void resync(uint8_t ab){previous=ab&3;quarter=0;}
    void mode(uint8_t n){if(validMode(n)){threshold=n;quarter=0;}}
    int sample(uint8_t ab){
        ab&=3;
        static const int8_t gray[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
        const uint8_t changed=previous^ab;
        if(changed&1)++edgeA;
        if(changed&2)++edgeB;
        if(changed==3){quarter=0;++invalid;previous=ab;return 0;}
        const int d=gray[(previous<<2)|ab];previous=ab;
        if(d>0)++plus;else if(d<0)++minus;
        quarter+=d;
        if(quarter>=threshold){quarter=0;return 1;}
        if(quarter<=-int(threshold)){quarter=0;return -1;}
        return 0;
    }
    uint32_t invalidTransitions()const{return invalid;}
    uint32_t positiveEdges()const{return plus;}
    uint32_t negativeEdges()const{return minus;}
    uint32_t aEdges()const{return edgeA;}
    uint32_t bEdges()const{return edgeB;}
private:
    uint8_t previous=3,threshold=2;
    int8_t quarter=0;
    uint32_t invalid=0,plus=0,minus=0,edgeA=0,edgeB=0;
};
class EncoderFilter {
public:
    void reset(uint8_t ab){stable=candidate=ab&3;votes=2;}
    bool sample(uint8_t ab){
        ab&=3;
        if(ab!=candidate){candidate=ab;votes=1;return false;}
        if(votes<2)++votes;
        if(votes==2&&stable!=candidate){stable=candidate;return true;}
        return false;
    }
    uint8_t state()const{return stable;}
private:
    uint8_t stable=3,candidate=3,votes=2;
};
class EncoderQueue {
public:
    bool push(int step){if(!step)return true;if(count==128)return false;events[tail++&127]=step>0?1:-1;++count;return true;}
    int pop(){if(!count)return 0;--count;return events[head++&127];}
    bool pending()const{return count!=0;}
    void clear(){head=tail=count=0;}
private:
    int8_t events[128]={};
    uint8_t head=0,tail=0,count=0;
};
namespace EncoderCalibration {
struct Reading {uint32_t plus,minus,invalid,a,b;Reading(uint32_t p=0,uint32_t m=0,uint32_t i=0,uint32_t ea=0,uint32_t eb=0):plus(p),minus(m),invalid(i),a(ea),b(eb){}};
inline int32_t net(const Reading& r){return int32_t(r.plus-r.minus);}
inline Reading difference(const Reading& a,const Reading& b){return {a.plus-b.plus,a.minus-b.minus,a.invalid-b.invalid,a.a-b.a,a.b-b.b};}
struct Result {uint8_t edges;bool reversed;Result(uint8_t n=0,bool r=false):edges(n),reversed(r){}};
inline Result infer(const Reading& cw,const Reading& ccw){
    const int32_t x=net(cw),y=net(ccw);
    if(!x||!y||(x>0)==(y>0)||cw.invalid||ccw.invalid||!cw.a||!cw.b||!ccw.a||!ccw.b)return {};
    for(uint8_t n=1;n<=4;n*=2){
        const int target=10*n;
        if((x==target&&y==-target)||(x==-target&&y==target))return {n,x<0};
    }
    return {};
}
}
