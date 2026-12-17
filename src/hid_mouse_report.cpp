#include "hid_mouse_report.h"
#include <string.h>

namespace HIDMouse {
namespace {
struct Globals {
    uint32_t page = 0, size = 0, count = 0;
    int32_t minimum = 0;
    uint8_t id = 0;
};
struct Locals {
    uint32_t usages[32] = {};
    uint32_t minimum = 0, maximum = 0;
    uint8_t count = 0;
    bool range = false;
};
uint32_t unsignedItem(const uint8_t* p, unsigned n) {
    uint32_t value = 0; for(unsigned i=0;i<n;++i)value |= uint32_t(p[i]) << (8*i); return value;
}
int32_t signedItem(uint32_t value, unsigned n) {
    if(n && n<4 && (value & (1u << (n*8-1)))) value |= UINT32_MAX << (n*8);
    return int32_t(value);
}
uint32_t usageAt(const Locals& local, const Globals& global, uint32_t index) {
    uint32_t value;
    if(index<local.count)value=local.usages[index];
    else if(local.range && local.maximum>=local.minimum && index<=local.maximum-local.minimum)value=local.minimum+index;
    else return UINT32_MAX;
    return value>65535 ? value : (global.page<<16)|value;
}
Report* reportFor(Layout& layout, uint8_t id) {
    for(unsigned i=0;i<layout.count;++i)if(layout.reports[i].id==id)return &layout.reports[i];
    if(layout.count==MAX_REPORTS)return nullptr;
    Report* r=&layout.reports[layout.count++];r->id=id;return r;
}
bool hasFields(const Report& r) {
    if(r.x.size||r.y.size||r.wheel.size||r.pan.size)return true;
    for(const auto& button:r.buttons)if(button.size)return true;
    return false;
}
int32_t readField(const Field& field, const uint8_t* data) {
    if(!field.size)return 0;
    uint32_t value=0;
    for(unsigned bit=0;bit<field.size;++bit)if(data[(field.offset+bit)/8]&(1u<<((field.offset+bit)%8)))value|=1u<<bit;
    if(field.signedValue && field.size<32 && (value & (1u<<(field.size-1))))value|=UINT32_MAX<<field.size;
    return int32_t(value);
}
}
bool parse(const uint8_t* descriptor, size_t length, Layout& layout) {
    layout=Layout{};
    if(!descriptor || !length || length>1024)return false;
    Globals global, saved[4]; unsigned savedCount=0,depth=0,mouseDepth=0;
    Locals local;
    for(size_t at=0;at<length;) {
        const uint8_t prefix=descriptor[at++];
        if(prefix==0xFE)return false;                                      
        unsigned n=prefix&3;if(n==3)n=4;
        if(n>length-at)return false;
        const uint32_t value=unsignedItem(descriptor+at,n);at+=n;
        const unsigned type=(prefix>>2)&3,tag=prefix>>4;
        if(type==1) {
            switch(tag) {
            case 0: if(value>65535)return false;global.page=value;break;
            case 1: global.minimum=signedItem(value,n);break;
            case 7: global.size=value;break;
            case 8: if(!value||value>255)return false;global.id=value;layout.reportIDs=true;break;
            case 9: global.count=value;break;
            case 10: if(savedCount==4)return false;saved[savedCount++]=global;break;
            case 11: if(!savedCount)return false;global=saved[--savedCount];break;
            default: break;
            }
        } else if(type==2) {
            if(tag==0){if(local.count==32)return false;local.usages[local.count++]=value;}
            else if(tag==1){local.minimum=value;local.range=true;}
            else if(tag==2)local.maximum=value;
        } else if(type==0) {
            if(tag==10){
                if(depth==32)return false;
                ++depth;
                if(!mouseDepth && usageAt(local,global,0)==0x00010002u)mouseDepth=depth;
            } else if(tag==12){
                if(!depth)return false;
                --depth;if(depth<mouseDepth)mouseDepth=0;
            } else if(tag==8){
                if(!global.size||global.size>32||!global.count||global.count>4096/global.size)return false;
                Report* r=reportFor(layout,global.id);if(!r)return false;
                const uint32_t bits=global.size*global.count;
                if(bits>4096-r->bits)return false;
                const bool variable=(value&2)!=0,relative=(value&4)!=0,constant=(value&1)!=0;
                if(mouseDepth && variable && !constant)for(uint32_t i=0;i<global.count;++i){
                    const uint32_t usage=usageAt(local,global,i);
                    Field f;f.offset=r->bits+i*global.size;f.size=global.size;f.signedValue=global.minimum<0;
                    if(relative && usage==0x00010030u)r->x=f;
                    else if(relative && usage==0x00010031u)r->y=f;
                    else if(relative && usage==0x00010038u){r->wheel=f;layout.hasWheel=true;}
                    else if(relative && usage==0x000C0238u)r->pan=f;
                    else if((usage>>16)==9 && (usage&65535)>=1 && (usage&65535)<=MAX_BUTTONS)r->buttons[(usage&65535)-1]=f;
                }
                r->bits+=bits;
            }
            local=Locals{};
        }
    }
    if(depth || savedCount)return false;
    bool x=false,y=false;
    for(unsigned i=0;i<layout.count;++i){
        const Report& r=layout.reports[i];
        if(layout.reportIDs && !r.id)return false;
        x|=r.x.size!=0;y|=r.y.size!=0;
    }
    return x&&y;
}
void bootLayout(Layout& layout) {
    layout=Layout{};layout.count=1;layout.bootFallback=true;
    Report& r=layout.reports[0];r.bits=24;
    r.x.offset=8;r.x.size=8;r.x.signedValue=true;
    r.y.offset=16;r.y.size=8;r.y.signedValue=true;
    for(unsigned i=0;i<3;++i){r.buttons[i].offset=i;r.buttons[i].size=1;}
}
Decode decode(const Layout& layout,const uint8_t* data,size_t length,Event& event) {
    event=Event{};
    if(!data || !length)return Decode::ShortPacket;
    uint8_t id=0;if(layout.reportIDs){id=*data++;--length;}
    const Report* report=nullptr;
    for(unsigned i=0;i<layout.count;++i)if(layout.reports[i].id==id){report=&layout.reports[i];break;}
    if(!report || !hasFields(*report))return Decode::OtherReport;
    if(length<(report->bits+7u)/8)return Decode::ShortPacket;
    event.x=readField(report->x,data);event.y=readField(report->y,data);
    event.wheel=readField(report->wheel,data);event.pan=readField(report->pan,data);
    for(unsigned i=0;i<MAX_BUTTONS;++i)if(report->buttons[i].size){event.buttonMask|=1u<<i;if(readField(report->buttons[i],data))event.buttons|=1u<<i;}
    return Decode::Mouse;
}
}
