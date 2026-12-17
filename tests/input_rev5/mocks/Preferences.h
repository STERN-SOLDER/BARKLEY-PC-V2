#pragma once
#include <cstddef>
#include <cstdint>
namespace BackendPrefs {
inline bool& value(){static bool v=false;return v;}                            
inline uint8_t& mode(){static uint8_t v=0;return v;}                             
inline bool& fail(){static bool v=false;return v;}
inline bool& failWrite(){static bool v=false;return v;}
}
struct Preferences {
 bool begin(const char*,bool){return !BackendPrefs::fail();}
 bool getBool(const char*,bool){return BackendPrefs::value();}
 uint8_t getUChar(const char*,uint8_t fallback){return BackendPrefs::mode()?BackendPrefs::mode():fallback;}
 size_t putUChar(const char*,uint8_t v){if(BackendPrefs::fail()||BackendPrefs::failWrite())return 0;BackendPrefs::mode()=v;return 1;}
 void end(){}
};
