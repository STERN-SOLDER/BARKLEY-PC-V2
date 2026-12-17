#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <mbedtls/sha256.h>
#include "io_workspace.h"
                                                                              
                                                                                
namespace ImageStream {
using Progress=void (*)(const char*,uint8_t);
inline uint32_t le32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
template<class File> bool verify(File& f,uint8_t segments,uint8_t* completeSHA=nullptr,Progress progress=nullptr,uint8_t* borrowed=nullptr,size_t borrowedBytes=0,uint8_t* snapshot=nullptr,size_t snapshotBytes=0){
 AppIO::Workspace workspace(borrowed,borrowedBytes);
 if(!workspace||(snapshot&&snapshotBytes<f.size())||!f.seek(0))return false;
 mbedtls_sha256_context image,whole;mbedtls_sha256_init(&image);mbedtls_sha256_init(&whole);
 bool ok=mbedtls_sha256_starts_ret(&image,0)==0&&mbedtls_sha256_starts_ret(&whole,0)==0;
 uint8_t* const data=workspace.data();const size_t capacity=workspace.capacity();uint32_t pos=0,size=f.size();
 auto read=[&](uint32_t count,bool payload){
  if(count>size-pos||count>capacity||f.read(data,count)!=count)return false;
  if(snapshot)memcpy(snapshot+pos,data,count);
  pos+=count;
  if(mbedtls_sha256_update_ret(&whole,data,count)||(payload&&mbedtls_sha256_update_ret(&image,data,count)))return false;
  if(progress)progress("Checking SD file",uint8_t(uint64_t(pos)*100/size));
  delay(0);return true;
 };
 uint8_t checksum=0xef;
 ok=ok&&read(24,true);
 for(unsigned i=0;ok&&i<segments;++i){
  ok=read(8,true);if(!ok)break;uint32_t length=le32(data+4);
  if(!length||length>size-pos){ok=false;break;}
  while(ok&&length){uint32_t count=length>capacity?capacity:length;ok=read(count,true);if(ok)for(unsigned j=0;j<count;++j)checksum^=data[j];length-=count;}
 }
 const uint32_t check=pos|15u;uint8_t calculated[32],embedded[32],wholeDigest[32];
 const uint32_t tail=check+1-pos;
 if(ok)ok=check+33==size&&read(tail,true)&&data[tail-1]==checksum;
                                                                
                                                                            
                                                                            
 if(ok)ok=mbedtls_sha256_finish_ret(&image,calculated)==0;
 if(ok){ok=read(32,false);if(ok){for(unsigned i=0;i<32;++i)embedded[i]=data[i];ok=!memcmp(calculated,embedded,32);}}
 if(ok)ok=mbedtls_sha256_finish_ret(&whole,wholeDigest)==0;
 if(ok&&completeSHA)memcpy(completeSHA,wholeDigest,32);
 mbedtls_sha256_free(&image);mbedtls_sha256_free(&whole);return ok;
}
}
