#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cassert>
#include <cstdio>
using String=std::string;
inline uint32_t nowMs=10000;inline uint32_t millis(){return nowMs;}
inline size_t strlcpy(char* d,const char* s,size_t n){size_t l=strlen(s);if(n){size_t k=std::min(l,n-1);memcpy(d,s,k);d[k]=0;}return l;}
