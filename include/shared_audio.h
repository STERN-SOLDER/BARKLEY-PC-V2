#pragma once
#include <Preferences.h>
#include <stdint.h>
                                                                         
                                                                                
namespace SharedAudio {
inline uint8_t volume(uint8_t fallback=50){
 Preferences p;uint8_t value=fallback;
 if(p.begin("bpc-audio",true)){value=p.getUChar("volume",fallback);p.end();}
 return value<=100?value:fallback;
}
inline bool setVolume(uint8_t value){
 if(value>100)return false;Preferences p;if(!p.begin("bpc-audio",false))return false;
 const bool ok=p.putUChar("volume",value)==1;p.end();return ok;
}
}
