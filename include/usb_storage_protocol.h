#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

                                                                       
                                                                               
namespace USBStorageProtocol {
struct Interface { uint8_t number=0, in=0, out=0; uint16_t inMPS=0, outMPS=0; };
inline uint32_t le32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint32_t be32(const uint8_t* p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
inline void putLE32(uint8_t* p,uint32_t x){for(unsigned i=0;i<4;++i)p[i]=uint8_t(x>>(8*i));}
inline bool parse(const uint8_t* p,size_t n,Interface& result){
    result=Interface{};
    if(!p||n<9||p[0]!=9||p[1]!=2||size_t(p[2]|uint16_t(p[3])<<8)!=n)return false;
    Interface candidate;bool match=false,found=false;unsigned eps=0;
    for(size_t at=9;at<n;){
        if(n-at<2||p[at]<2||p[at]>n-at)return false;
        const uint8_t* d=p+at;const unsigned len=d[0];
        if(d[1]==4){
            if(len<9)return false;
            if(match&&eps==2&&candidate.in&&candidate.out&&!found){result=candidate;found=true;}
            match=d[3]==0&&d[4]==2&&d[5]==8&&d[6]==6&&d[7]==0x50;
            candidate=Interface{};candidate.number=d[2];eps=0;
        }else if(d[1]==5&&match){
            if(len<7||++eps>2||(d[3]&3)!=2||(d[2]&0x70)||!(d[2]&15))return false;
            const uint16_t m=d[4]|uint16_t(d[5])<<8;
            if(m!=8&&m!=16&&m!=32&&m!=64)return false;
            if(d[2]&0x80){if(candidate.in)return false;candidate.in=d[2];candidate.inMPS=m;}
            else{if(candidate.out)return false;candidate.out=d[2];candidate.outMPS=m;}
        }
        at+=len;
    }
    if(match&&eps==2&&candidate.in&&candidate.out&&!found){result=candidate;found=true;}
    return found;
}
enum class Command { Inquiry, Ready, Sense, Capacity, Sector0 };
inline uint8_t opcode(Command c){
    switch(c){case Command::Inquiry:return 0x12;case Command::Ready:return 0;case Command::Sense:return 3;case Command::Capacity:return 0x25;case Command::Sector0:return 0x28;}return 0xFF;
}
inline uint32_t transferLength(Command c,uint32_t block){
    switch(c){case Command::Inquiry:return 36;case Command::Ready:return 0;case Command::Sense:return 18;case Command::Capacity:return 8;case Command::Sector0:return block;}return 0;
}
inline bool cbw(uint8_t* out,Command c,uint32_t tag,uint32_t block){
    if(!out||unsigned(c)>unsigned(Command::Sector0))return false;
    if(c==Command::Sector0&&(block<512||block>4096||(block&(block-1))))return false;
    memset(out,0,31);putLE32(out,0x43425355);putLE32(out+4,tag);
    putLE32(out+8,transferLength(c,block));out[12]=0x80;out[14]=6;
    switch(c){
    case Command::Inquiry:out[15]=0x12;out[19]=36;break;
    case Command::Ready:break;
    case Command::Sense:out[15]=3;out[19]=18;break;
    case Command::Capacity:out[15]=0x25;out[14]=10;break;
    case Command::Sector0:out[15]=0x28;out[14]=10;out[23]=1;break;
    }
    return true;
}
                                                                            
inline bool csw(const uint8_t* p,size_t n,uint32_t tag,uint32_t expected,uint32_t actual,uint8_t& status){
    if(!p||n!=13||le32(p)!=0x53425355||le32(p+4)!=tag||p[12]>1||actual>expected)return false;
    if(le32(p+8)!=expected-actual)return false;
    status=p[12];return true;
}
inline bool capacity(const uint8_t* p,size_t n,uint32_t& block,uint64_t& bytes){
    if(!p||n!=8)return false;
    const uint32_t last=be32(p),size=be32(p+4);
    if(last==0xFFFFFFFF||size<512||size>4096||(size&(size-1)))return false;
    block=size;bytes=(uint64_t(last)+1)*size;return true;
}
}
