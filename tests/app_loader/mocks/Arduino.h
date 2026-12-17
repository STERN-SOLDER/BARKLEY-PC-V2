#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <algorithm>
#include <vector>
#include <cstdio>
using std::min;
inline unsigned waits=0,yields=0;inline void delay(unsigned n){waits+=n;++yields;}
inline size_t strlcpy(char* d,const char* s,size_t n){size_t z=strlen(s);if(n){size_t k=min(z,n-1);memcpy(d,s,k);d[k]=0;}return z;}
struct String:std::string {using std::string::string;String(const std::string& s):std::string(s){}int lastIndexOf(char c)const{auto n=rfind(c);return n==npos?-1:int(n);}String substring(size_t n)const{return substr(n);}bool endsWith(const char* s)const{size_t n=strlen(s);return size()>=n&&!compare(size()-n,n,s);}};
inline struct SerialMock {template<class...T>void printf(const char*,T...){}void println(const char*){}void flush(){}}Serial;
