#pragma once
#include <stdint.h>
#include <stddef.h>

namespace USBMouseConfig {
struct Interface {
    uint8_t number=0, endpoint=0, interval=0;
    uint16_t packetSize=0, reportLength=0;
    bool bootMouse=false;
};
struct List { Interface items[8]; unsigned count=0; };
inline uint16_t word(const uint8_t* p){return uint16_t(p[0]) | uint16_t(p[1])<<8;}
                                                                                   
inline bool parse(const uint8_t* bytes,size_t length,List& result){
    result=List{};
    if(!bytes||length<9||length>4096||bytes[0]<9||bytes[1]!=2||word(bytes+2)!=length)return false;
    Interface current;bool eligible=false;
    const auto save=[&](){
        if(eligible&&current.endpoint&&(current.reportLength||current.bootMouse)){
            if(result.count==8)return false;
            result.items[result.count++]=current;
        }
        return true;
    };
    for(size_t at=0;at<length;){
        if(length-at<2||bytes[at]<2||bytes[at]>length-at)return false;
        const uint8_t* p=bytes+at;const unsigned n=p[0];
        if(p[1]==4){
            if(!save()||n<9)return false;
            current=Interface{};eligible=p[3]==0&&p[5]==3&&(p[7]==0||p[7]==2);
            if(eligible){current.number=p[2];current.bootMouse=p[6]==1&&p[7]==2;}
        }else if(eligible&&p[1]==0x21){
            if(n<6||n<6u+3u*p[5])return false;
            for(unsigned i=0;i<p[5];++i)if(p[6+i*3]==0x22)current.reportLength=word(p+7+i*3);
        }else if(eligible&&p[1]==5){
            if(n<7)return false;
            if((p[2]&0x80)&&(p[2]&15)&&(p[3]&3)==3&&!current.endpoint){
                const uint16_t packet=word(p+4)&0x7FF;
                if(!packet||packet>64||!p[6])return false;
                current.endpoint=p[2];current.packetSize=packet;current.interval=p[6];
            }
        }
        at+=n;
    }
    if(!save())return false;
                                                                                    
    for(unsigned i=0;i<result.count;++i)if(result.items[i].bootMouse){
        const Interface first=result.items[i];for(unsigned j=i;j>0;--j)result.items[j]=result.items[j-1];result.items[0]=first;break;
    }
    return true;
}
}
