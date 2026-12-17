#pragma once
#include "Arduino.h"
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>
namespace Mock {inline std::filesystem::path root;inline int cuts=-1,calls=0;inline bool writeFail=false;inline void after(){if(cuts>=0&&calls++==cuts)throw std::runtime_error("power cut");}inline auto path(const char* p){return root/(std::string(p).substr(1));}}
#define FILE_WRITE "wb"
#define FILE_READ "rb"
struct File {
 std::shared_ptr<FILE> f;std::filesystem::path p;bool directory=false;
 size_t next=0;std::string label;
 operator bool()const{return bool(f)||directory;}bool isDirectory()const{return directory;}
 size_t size()const{return directory?0:std::filesystem::exists(p)?std::filesystem::file_size(p):0;}
 size_t read(uint8_t* d,size_t n){return f?fread(d,1,n,f.get()):0;}size_t readBytes(char* d,size_t n){return read((uint8_t*)d,n);}
 size_t write(const uint8_t* d,size_t n){if(Mock::writeFail)return 0;size_t got=f?fwrite(d,1,n,f.get()):0;if(f)fflush(f.get());Mock::after();return got;}
 size_t print(const char* s){return write((const uint8_t*)s,strlen(s));}size_t print(char c){return write((const uint8_t*)&c,1);}
 bool seek(size_t x){return f&&fseek(f.get(),x,SEEK_SET)==0;}void flush(){if(f)fflush(f.get());}void close(){f.reset();directory=false;}
 const char* name(){label=p.filename().string();return label.c_str();}
 File openNextFile(){
  if(!directory)return {};
  auto it=std::filesystem::directory_iterator(p);
  for(size_t i=0;i<next&&it!=std::filesystem::directory_iterator();++i)++it;
  if(it==std::filesystem::directory_iterator())return {};
  ++next;File out;out.p=it->path();out.directory=it->is_directory();
  if(!out.directory){if(FILE* stream=fopen(out.p.c_str(),FILE_READ))out.f={stream,fclose};}return out;
 }
};
inline struct SDMock {
 bool exists(const char* p){return std::filesystem::exists(Mock::path(p));}
 bool mkdir(const char* p){bool ok=std::filesystem::create_directories(Mock::path(p));Mock::after();return ok;}
 bool remove(const char* p){bool ok=std::filesystem::remove(Mock::path(p));Mock::after();return ok;}
 bool rmdir(const char* p){return std::filesystem::is_directory(Mock::path(p))&&std::filesystem::remove(Mock::path(p));}
 bool rename(const char* from,const char* to){if(!exists(from)||exists(to))return false;std::filesystem::rename(Mock::path(from),Mock::path(to));Mock::after();return true;}
 File open(const char* path,const char* mode=FILE_READ){File f;f.p=Mock::path(path);f.directory=std::filesystem::is_directory(f.p);if(!f.directory){FILE* p=fopen(f.p.c_str(),mode);if(p)f.f={p,fclose};}return f;}
}SD;
