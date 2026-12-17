#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
namespace AppRemoval {
enum class Result {Removed,Invalid,NotFile,OpenFailed,BinFailed,HashFailed};
inline bool validID(const char* id){
 if(!id)return false;size_t n=strlen(id);if(!n||n>24)return false;
 for(size_t i=0;i<n;++i){char c=id[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}
 return true;
}
template<class FS> Result remove(FS& fs,const char* id){
 if(!validID(id))return Result::Invalid;
 char bin[40],sha[44];snprintf(bin,sizeof(bin),"/apps/%s.bin",id);snprintf(sha,sizeof(sha),"/apps/%s.sha256",id);
                                                                                
 const char* paths[]={bin,sha};for(const char* path:paths)if(fs.exists(path)){
  auto f=fs.open(path);if(!f)return Result::OpenFailed;const bool directory=f.isDirectory();f.close();if(directory)return Result::NotFile;
 }
                                                                            
 if(fs.exists(bin)&&!fs.remove(bin))return Result::BinFailed;
 if(fs.exists(sha)&&!fs.remove(sha))return Result::HashFailed;
 return Result::Removed;                                                      
}
}
