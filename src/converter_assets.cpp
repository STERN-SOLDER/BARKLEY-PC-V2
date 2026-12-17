#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "converter_assets.h"
#include <esp_partition.h>
#include <mbedtls/sha256.h>
#include <string.h>
namespace ConverterAssets {
namespace {
struct Header{char magic[8];uint32_t version,count;};
struct Entry{char name[24];uint32_t offset,bytes,original;uint8_t digest[32];};
static_assert(sizeof(Header)==16&&sizeof(Entry)==68,"Converter pack format");
const char* const names[]={"ffmpeg.js","814.ffmpeg.js","ffmpeg-core.js","ffmpeg-core.wasm"};
const esp_partition_t* partition=nullptr;
Entry entries[4];bool examined=false,valid=false,checked[4]={};
bool initialize(){
 if(examined)return valid;examined=true;
 partition=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
 if(!partition||partition->address!=0x810000||partition->size<4096)return false;
 Header header{};
 if(esp_partition_read(partition,0,&header,sizeof(header))!=ESP_OK||memcmp(header.magic,"BPCVCON1",8)||header.version!=1||header.count!=4)return false;
 if(esp_partition_read(partition,sizeof(header),entries,sizeof(entries))!=ESP_OK)return false;
 uint32_t end=4096;
 for(unsigned i=0;i<4;++i){const auto& e=entries[i];
  if(!memchr(e.name,0,sizeof(e.name))||strcmp(e.name,names[i])||e.offset<end||e.offset>partition->size||!e.bytes||e.bytes>partition->size-e.offset||!e.original||e.original>64UL*1024*1024)return false;
  end=e.offset+e.bytes;
 }
 return valid=true;
}
}
bool find(const char* name,Asset& result){
 if(!name||!initialize())return false;
 for(uint8_t i=0;i<4;++i)if(!strcmp(name,names[i])){result.offset=entries[i].offset;result.bytes=entries[i].bytes;result.index=i;return true;}
 return false;
}
bool read(const Asset& a,uint32_t offset,void* buffer,size_t bytes){
 return initialize()&&a.index<4&&a.offset==entries[a.index].offset&&a.bytes==entries[a.index].bytes&&offset<=a.bytes&&bytes<=a.bytes-offset&&esp_partition_read(partition,a.offset+offset,buffer,bytes)==ESP_OK;
}
bool verify(const Asset& a,void* workspace,size_t capacity,void(*yield)()){
 if(!initialize()||a.index>=4||a.offset!=entries[a.index].offset||a.bytes!=entries[a.index].bytes||!workspace||!capacity)return false;
 if(checked[a.index])return true;
 mbedtls_sha256_context hash;mbedtls_sha256_init(&hash);
 bool ok=mbedtls_sha256_starts_ret(&hash,0)==0;
 for(uint32_t at=0;ok&&at<a.bytes;){size_t n=a.bytes-at;if(n>capacity)n=capacity;
  ok=read(a,at,workspace,n)&&mbedtls_sha256_update_ret(&hash,static_cast<uint8_t*>(workspace),n)==0;at+=n;if(yield)yield();
 }
 uint8_t digest[32];ok=ok&&mbedtls_sha256_finish_ret(&hash,digest)==0&&!memcmp(digest,entries[a.index].digest,32);
 mbedtls_sha256_free(&hash);if(ok)checked[a.index]=true;return ok;
}
}
#endif
