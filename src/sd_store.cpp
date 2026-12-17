#include "sd_store.h"
#include "file_path.h"
#include <SD.h>
#include <mbedtls/sha256.h>
#include <string.h>
namespace SDStore {
namespace {
constexpr const char* JOURNAL="/bpc_tmp/commit.dat";
constexpr const char* BACK="/bpc_tmp/old.dat";
constexpr const char* HASHBACK="/bpc_tmp/old.sha";
constexpr const char* HASHTEMP="/bpc_tmp/hash.part";
struct LegacyRecord {uint32_t magic,size;char path[64],digest[65];uint8_t app,hadData,hadHash;uint32_t crc;};
struct Record { uint32_t magic,size; char path[FilePath::MAX+1],digest[65]; uint8_t app,hadData,hadHash; uint32_t crc; };
uint32_t crc(const Record& r) { uint32_t h=2166136261; const auto* p=(const uint8_t*)&r; for(size_t i=0;i<offsetof(Record,crc);++i)h=(h^p[i])*16777619U; return h; }
String sidecar(const char* path) { String p(path); p.remove(p.length()-4); return p+".sha256"; }
bool removeIf(const char* p) { return !SD.exists(p)||SD.remove(p); }
bool matching(const Record& r,Progress progress=nullptr) {
    File f=SD.open(r.path); if(!f || f.size()!=r.size) return false; f.close();
    char h[65]; if(!hash(r.path,h,progress)||strcmp(h,r.digest)) return false;
    if(r.app) { File s=SD.open(sidecar(r.path)); char d[65]={}; if(!s||s.readBytes(d,64)!=64||memcmp(d,r.digest,64)) return false; }
    return true;
}
}
bool hash(const char* path,char digest[65],Progress progress) {
    File f=SD.open(path); if(!f || f.isDirectory())return false;
    mbedtls_sha256_context ctx; mbedtls_sha256_init(&ctx); bool ok=mbedtls_sha256_starts_ret(&ctx,0)==0;
    uint8_t data[1024],out[32]; const size_t size=f.size(); size_t done=0;
    while(ok && done<size) { size_t n=min(sizeof(data),size-done); ok=f.read(data,n)==n && mbedtls_sha256_update_ret(&ctx,data,n)==0; done+=n; if(progress)progress(done,size); delay(0); }
    ok=ok&&mbedtls_sha256_finish_ret(&ctx,out)==0; mbedtls_sha256_free(&ctx);
    if(ok)for(int i=0;i<32;++i)snprintf(digest+i*2,3,"%02x",out[i]); return ok;
}
bool recover(Progress progress) {
    if(!SD.exists(JOURNAL)) return !SD.exists(BACK) && !SD.exists(HASHBACK);
    Record r={}; File f=SD.open(JOURNAL);bool ok=false;
    const size_t journalSize=f?f.size():0;uint32_t diskMagic=0;if(f&&journalSize>=4){f.read((uint8_t*)&diskMagic,4);f.seek(0);}
    if(f&&journalSize==sizeof(r)){ok=f.read((uint8_t*)&r,sizeof(r))==sizeof(r)&&r.magic==0x42504333&&r.crc==crc(r);}
    else if(f&&journalSize==sizeof(LegacyRecord)){
        LegacyRecord old{};ok=f.read((uint8_t*)&old,sizeof(old))==sizeof(old);
        uint32_t h=2166136261;const auto* p=(const uint8_t*)&old;for(size_t i=0;i<offsetof(LegacyRecord,crc);++i)h=(h^p[i])*16777619U;
        ok=ok&&old.magic==0x42504332&&old.crc==h&&!old.path[63]&&!old.digest[64];
        if(ok){r.size=old.size;strlcpy(r.path,old.path,sizeof(r.path));strlcpy(r.digest,old.digest,sizeof(r.digest));r.app=old.app;r.hadData=old.hadData;r.hadHash=old.hadHash;}
    }
    f.close();
    if(!ok&&(journalSize<sizeof(LegacyRecord)||(diskMagic==0x42504333&&journalSize<sizeof(Record)))&&!SD.exists(BACK)&&!SD.exists(HASHBACK))
        return removeIf(TEMP)&&removeIf(HASHTEMP)&&SD.remove(JOURNAL);
    if(!ok||r.path[FilePath::MAX]||r.digest[64]||r.app>1||!FilePath::valid(r.path,false)||
       (r.app&&(strncmp(r.path,"/apps/",6)||!String(r.path).endsWith(".bin"))))return false;
    if(!matching(r,progress)) {
        if(SD.exists(BACK)) { if(!removeIf(r.path)||!SD.rename(BACK,r.path))return false; }
        else if(!r.hadData && !removeIf(r.path)) return false;
        if(r.app) {
            const String p=sidecar(r.path);
            if(SD.exists(HASHBACK)) { if(!removeIf(p.c_str())||!SD.rename(HASHBACK,p.c_str()))return false; }
            else if(!r.hadHash && !removeIf(p.c_str()))return false;
        }
    }
                                                                                
    return removeIf(BACK)&&removeIf(HASHBACK)&&removeIf(TEMP)&&removeIf(HASHTEMP)&&SD.remove(JOURNAL);
}
bool prepare() {
    if(!SD.exists("/bpc_tmp")&&!SD.mkdir("/bpc_tmp"))return false;
    if(!recover())return false;
    return removeIf(TEMP)&&removeIf(HASHTEMP);
}
bool publish(const char* path,bool app,const char* digest,uint32_t size,Progress progress) {
    Record r={}; r.magic=0x42504333; r.size=size; r.app=app;
    if(!FilePath::valid(path,false)||strlen(path)>=sizeof(r.path)||strlen(digest)!=64)return false;
    strlcpy(r.path,path,sizeof(r.path)); strlcpy(r.digest,digest,sizeof(r.digest));
    const String sp=app?sidecar(path):String(""); r.hadData=SD.exists(path); r.hadHash=app&&SD.exists(sp);
    if(app) { File f=SD.open(HASHTEMP,FILE_WRITE); if(!f)return false; bool ok=f.print(digest)==64 && f.print('\n')==1; f.flush(); f.close(); if(!ok)return false; }
    r.crc=crc(r);
    File j=SD.open(JOURNAL,FILE_WRITE); if(!j)return false;
    bool ok=j.write((const uint8_t*)&r,sizeof(r))==sizeof(r); j.flush(); j.close();
    Record check={}; j=SD.open(JOURNAL); ok=ok&&j&&j.read((uint8_t*)&check,sizeof(check))==sizeof(check)&&!memcmp(&r,&check,sizeof(r)); j.close();
    if(!ok)return false;
    if(r.hadData)ok=SD.rename(path,BACK);
    if(ok&&r.hadHash)ok=SD.rename(sp.c_str(),HASHBACK);
    if(ok)ok=SD.rename(TEMP,path);
    if(ok&&app)ok=SD.rename(HASHTEMP,sp.c_str());
    const bool published=ok&&matching(r,progress);
    const bool recovered=recover(progress); return published&&recovered;
}
bool musicValid(const char* path) {
    File f=SD.open(path,FILE_READ);if(!f||f.isDirectory()||f.size()<8)return false;
    uint8_t p[10];uint32_t start=0;
    if(f.read(p,10)==10&&!memcmp(p,"ID3",3)) {
        if(p[3]<2||p[3]>4||(p[6]|p[7]|p[8]|p[9])&0x80)return false;
        const uint64_t skip=10ULL+(uint32_t(p[6])<<21)+(uint32_t(p[7])<<14)+(uint32_t(p[8])<<7)+p[9]+(p[3]==4&&(p[5]&16)?10:0);
        if(skip>=f.size())return false;start=skip;
    }
    auto frame=[](const uint8_t* h,uint32_t& rate)->uint32_t {
        if(h[0]!=255||(h[1]&0xe0)!=0xe0||((h[1]>>1)&3)!=1)return 0;
        int v=(h[1]>>3)&3,r=(h[2]>>2)&3,b=h[2]>>4;if(v==1||r==3||!b||b==15)return 0;
        const uint16_t hi[]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320};
        const uint16_t lo[]={0,8,16,24,32,40,48,56,64,80,96,112,128,144,160};
        const uint32_t rates[]={44100,48000,32000};rate=rates[r]>>(v==3?0:v==2?1:2);
        return (v==3?144000UL:72000UL)*(v==3?hi[b]:lo[b])/rate+((h[2]>>1)&1);
    };
    uint8_t cache[1024];uint32_t cacheAt=UINT32_MAX,cacheBytes=0;
    auto readHeader=[&](uint32_t at)->bool {
        if(cacheAt==UINT32_MAX||at<cacheAt||uint64_t(at)+4>uint64_t(cacheAt)+cacheBytes) {
            cacheAt=at;cacheBytes=min(uint32_t(sizeof(cache)),uint32_t(f.size()-at));
            if(!f.seek(at)||f.read(cache,cacheBytes)!=cacheBytes)return false;
        }
        if(cacheBytes<4)return false;memcpy(p,cache+at-cacheAt,4);return true;
    };
                                                                                  
    const uint32_t end=min(uint32_t(f.size()-8),start+65536);
    for(uint32_t at=start;at<=end;++at) {
        uint32_t rate=0,nextRate=0;if(!readHeader(at))return false;
        const uint32_t n=frame(p,rate);if(n<24||uint64_t(at)+n+4>f.size())continue;
        if(!f.seek(at+n)||f.read(p,4)!=4)return false;
        const uint32_t next=frame(p,nextRate);
        if(next>=24&&rate==nextRate&&uint64_t(at)+n+next<=f.size())return true;
        delay(0);
    }return false;
}
bool imageValid(const char* path,bool bmp) {
    File f=SD.open(path); if(!f||f.isDirectory())return false;
    if(!bmp)return f.size()==320*240*2;
    uint8_t h[54]; if(f.read(h,sizeof(h))!=sizeof(h))return false;
    auto u16=[&](int p){return uint16_t(h[p]|uint16_t(h[p+1])<<8);};
    auto u32=[&](int p){return uint32_t(h[p])|uint32_t(h[p+1])<<8|uint32_t(h[p+2])<<16|uint32_t(h[p+3])<<24;};
    const int32_t height=int32_t(u32(22)); const uint32_t off=u32(10),dib=u32(14);
    return h[0]=='B'&&h[1]=='M'&&dib>=40&&dib<=f.size()-14&&off>=14+dib&&off<=f.size()&&u32(18)==320&&
        (height==240||height==-240)&&u16(26)==1&&u16(28)==24&&!u32(30)&&f.size()-off>=320*240*3;
}
}
