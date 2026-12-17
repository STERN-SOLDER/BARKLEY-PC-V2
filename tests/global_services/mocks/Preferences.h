#pragma once
#include "Arduino.h"
inline std::map<std::string,std::vector<uint8_t>> blobs;
inline std::map<std::string,uint8_t> values;
inline std::map<std::string,String> strings;
inline bool nvsFail=false;inline unsigned writes=0;
struct Preferences{
 String ns;bool begin(const char* s,bool){ns=s;return true;}void end(){}
 uint8_t getUChar(const char* k,uint8_t d){auto i=values.find(ns+"/"+k);return i==values.end()?d:i->second;}
 size_t putUChar(const char* k,uint8_t v){if(nvsFail)return 0;values[ns+"/"+k]=v;++writes;return 1;}
 bool getBool(const char* k,bool d){return getUChar(k,d)!=0;}
 String getString(const char* k,const char* d){auto i=strings.find(ns+"/"+k);return i==strings.end()?d:i->second;}
 size_t getBytesLength(const char* k){auto i=blobs.find(ns+"/"+k);return i==blobs.end()?0:i->second.size();}
 size_t getBytes(const char* k,void* p,size_t n){auto& b=blobs[ns+"/"+k];n=std::min(n,b.size());if(n)memcpy(p,b.data(),n);return n;}
 size_t putBytes(const char* k,const void* p,size_t n){if(nvsFail)return 0;auto b=static_cast<const uint8_t*>(p);blobs[ns+"/"+k]={b,b+n};++writes;return n;}
 bool remove(const char* k){strings.erase(ns+"/"+k);return true;}
};
