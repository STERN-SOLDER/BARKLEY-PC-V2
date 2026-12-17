#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <algorithm>
#include <cstdio>
using std::min;
inline void delay(unsigned){}
inline size_t strlcpy(char* d,const char* s,size_t n){size_t z=strlen(s);if(n){size_t k=min(z,n-1);memcpy(d,s,k);d[k]=0;}return z;}
struct String:std::string {
 using std::string::string;String(const std::string& s):std::string(s){}
 void remove(size_t at){erase(at);}bool endsWith(const char* tail)const{size_t n=strlen(tail);return size()>=n&&compare(size()-n,n,tail)==0;}
 size_t length()const{return size();}operator const char*()const{return c_str();}
};
