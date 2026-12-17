#pragma once
#include <map>
#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include <cassert>
inline std::map<std::string,std::vector<uint8_t>> ledgerBlobs;
inline bool ledgerFail=false;inline unsigned ledgerWrites=0;
struct Preferences {
 std::string ns;bool ro=false;
 bool begin(const char* n,bool r){ns=n;ro=r;return true;}void end(){}
 uint8_t getUChar(const char* k,uint8_t def){auto& b=ledgerBlobs[ns+"/"+k];return b.size()==1?b[0]:def;}
 size_t putUChar(const char* k,uint8_t v){return putBytes(k,&v,1);}
 size_t getBytesLength(const char* k){return ledgerBlobs[ns+"/"+k].size();}
 size_t getBytes(const char* k,void* p,size_t n){auto& b=ledgerBlobs[ns+"/"+k];if(b.size()!=n)return 0;memcpy(p,b.data(),n);return n;}
 size_t putBytes(const char* k,const void* p,size_t n){assert(!ro);if(ledgerFail)return 0;auto b=static_cast<const uint8_t*>(p);ledgerBlobs[ns+"/"+k]=std::vector<uint8_t>(b,b+n);++ledgerWrites;return n;}
};
