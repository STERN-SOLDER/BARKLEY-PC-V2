#pragma once
#include "Arduino.h"
#include <map>
#define FILE_READ "rb"
namespace LoaderMock {inline std::map<std::string,std::vector<uint8_t>> files;inline size_t sdBytes=0,sdReads=0,sdSeeks=0;}
struct File {std::vector<uint8_t> bytes;size_t pos=0;operator bool()const{return !bytes.empty();}bool isDirectory()const{return false;}size_t size()const{return bytes.size();}bool seek(size_t n){++LoaderMock::sdSeeks;pos=n;return n<=bytes.size();}size_t read(uint8_t* d,size_t n){++LoaderMock::sdReads;n=min(n,bytes.size()-pos);memcpy(d,bytes.data()+pos,n);pos+=n;LoaderMock::sdBytes+=n;return n;}const char* name()const{return "";}File openNextFile(){return {};}void close(){}};
inline struct SDMock {File open(const char* p,const char* =FILE_READ){File f;auto at=LoaderMock::files.find(p);if(at!=LoaderMock::files.end())f.bytes=at->second;return f;}bool exists(const char* p){return LoaderMock::files.count(p);}}SD;
