#pragma once
#include <stdint.h>
#include <stddef.h>
#include <esp_heap_caps.h>
                                                                                   
                                                                         
namespace AppIO {
constexpr size_t BLOCK=4096;
constexpr size_t LAUNCH_BLOCK=32768;
class Workspace {
 uint8_t* pointer_;size_t capacity_;bool owned_;
public:
 explicit Workspace(uint8_t* borrowed=nullptr,size_t bytes=0):pointer_(borrowed),capacity_(borrowed?(bytes<LAUNCH_BLOCK?bytes:LAUNCH_BLOCK):(bytes>=BLOCK?(bytes<LAUNCH_BLOCK?bytes:LAUNCH_BLOCK):BLOCK)),owned_(!borrowed){
  if(owned_){
   while(!(pointer_=static_cast<uint8_t*>(heap_caps_malloc(capacity_,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)))&&capacity_>BLOCK)capacity_/=2;
  }
 }
 ~Workspace(){if(owned_&&pointer_)heap_caps_free(pointer_);}
 Workspace(const Workspace&)=delete;Workspace& operator=(const Workspace&)=delete;
 explicit operator bool()const{return pointer_&&capacity_>=32;}
 uint8_t* data()const{return pointer_;}size_t capacity()const{return capacity_;}
};
}
