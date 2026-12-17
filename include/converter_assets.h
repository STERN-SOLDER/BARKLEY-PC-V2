#pragma once
#include <stdint.h>
#include <stddef.h>
namespace ConverterAssets {
struct Asset{uint32_t offset=0,bytes=0;uint8_t index=0;};
#if CONFIG_IDF_TARGET_ESP32S3
bool find(const char* name,Asset& result);
bool read(const Asset&,uint32_t offset,void* buffer,size_t bytes);
bool verify(const Asset&,void* workspace,size_t capacity,void(*yield)());
#else
inline bool find(const char*,Asset&){return false;}
inline bool read(const Asset&,uint32_t,void*,size_t){return false;}
inline bool verify(const Asset&,void*,size_t,void(*)()){return false;}
#endif
}
