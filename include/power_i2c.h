#pragma once
#include <Wire.h>
#include <stdint.h>
#include <stddef.h>
                                                                         
                                                                                
                                                                               
namespace PowerI2C {
inline uint8_t read(uint8_t address,uint8_t reg,uint8_t* out,size_t size){
 if(!out||!size||size>32)return 253;
 const unsigned attempts=address==0x75?2:1;
 uint8_t result=254;
 for(unsigned attempt=0;attempt<attempts;++attempt){
  Wire.beginTransmission(address);Wire.write(reg);
  result=Wire.endTransmission(address==0x75);
  if(result)return result;
  if(Wire.requestFrom(address,uint8_t(size))==size){
   for(size_t i=0;i<size;++i)out[i]=uint8_t(Wire.read());
   return 0;
  }
  result=254;
 }
 return result;                                                                 
}
}
