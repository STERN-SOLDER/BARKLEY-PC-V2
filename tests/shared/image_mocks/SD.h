#pragma once
#include "Arduino.h"
struct File {
 std::vector<uint8_t> bytes;size_t pos=0;
 operator bool()const{return !bytes.empty();}bool isDirectory()const{return false;}
 size_t size()const{return bytes.size();}
 bool seek(size_t n){pos=n;return n<=bytes.size();}
 size_t read(uint8_t *d,size_t n){n=min(n,bytes.size()-pos);memcpy(d,bytes.data()+pos,n);pos+=n;return n;}
 const char *name()const{return "/apps/gba_player.bin";}
 File openNextFile(){return {};}
 void close(){}
};
inline struct MockSD {File open(const char*){return {};}bool exists(const char*){return false;}} SD;
