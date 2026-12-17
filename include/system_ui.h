#pragma once
#include <Arduino.h>
                                                                                    
                                                                            
namespace SystemUI {
#if CONFIG_IDF_TARGET_ESP32S3
void videoFullscreen(bool enabled);
void imageFullscreen(bool enabled);
void gbaFullscreen(bool enabled);void listMode(bool enabled);
void sleepScreen(bool enabled);void launchScreen(bool enabled);
void transferMode(bool enabled);
void setRedraw(void (*callback)());bool animationActive();
bool serialCommand(const char* command);
void begin();void theme(uint16_t foreground);void invalidate();void poll();
#else
inline void imageFullscreen(bool){}inline void videoFullscreen(bool){}inline void listMode(bool){}inline void gbaFullscreen(bool){}inline void transferMode(bool){}
inline void sleepScreen(bool){}inline void launchScreen(bool){}
inline void setRedraw(void (*)()){}inline bool animationActive(){return false;}
inline bool serialCommand(const char*){return false;}
inline void begin(){}inline void theme(uint16_t){}inline void invalidate(){}inline void poll(){}
#endif
struct Frame {~Frame(){poll();}};
}
