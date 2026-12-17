#pragma once
#include <cstdlib>
#include <cstddef>
#include <cassert>
#include <map>
constexpr unsigned MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_SPIRAM=4;
namespace IOMemory {
inline bool fail=false,failPSRAM=false;inline size_t maxInternal=32768;
inline unsigned allocations=0,active=0,peak=0,internalActive=0,internalPeak=0;
inline std::map<void*,unsigned> live;
}
inline void* heap_caps_malloc(size_t n,unsigned caps){
 bool internal=caps==(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 assert(internal?(n>=4096&&n<=32768):caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(IOMemory::fail||(internal&&n>IOMemory::maxInternal)||(!internal&&IOMemory::failPSRAM))return nullptr;
 void* p=malloc(n);if(p){IOMemory::live[p]=caps;++IOMemory::allocations;++IOMemory::active;if(IOMemory::active>IOMemory::peak)IOMemory::peak=IOMemory::active;if(internal){++IOMemory::internalActive;if(IOMemory::internalActive>IOMemory::internalPeak)IOMemory::internalPeak=IOMemory::internalActive;}}return p;
}
inline void heap_caps_free(void* p){if(p){assert(IOMemory::active&&IOMemory::live.count(p));if(IOMemory::live[p]&(MALLOC_CAP_INTERNAL))--IOMemory::internalActive;IOMemory::live.erase(p);--IOMemory::active;free(p);}}
