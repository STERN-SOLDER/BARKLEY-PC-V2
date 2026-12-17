#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <algorithm>
#include <vector>
using std::min;
inline void delay(unsigned) {}
inline size_t strlcpy(char *d,const char *s,size_t n){size_t z=strlen(s);if(n){size_t k=min(z,n-1);memcpy(d,s,k);d[k]=0;}return z;}
struct String:std::string {
 using std::string::string;String(const std::string &s):std::string(s){}
 int lastIndexOf(char c)const {auto n=rfind(c);return n==npos?-1:int(n);}
 String substring(size_t n)const{return substr(n);}
 bool endsWith(const char *s)const{size_t n=strlen(s);return size()>=n&&!compare(size()-n,n,s);}
};
