#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <climits>
#include <vector>
#include <string>
#define PROGMEM
inline uint8_t pgm_read_byte(const uint8_t* p){return *p;}
#include "stern_logo.h"
#include "menu_wordmark.h"
constexpr uint16_t TFT_BLACK=0;uint16_t bright=0xfe60,muted=0x9300;
struct TFT{int clears=0,minLogo=INT_MAX,maxLogo=-1,minY=INT_MAX,maxY=-1;void fillRect(int x,int y,int w,int h,int){if(x<319&&x+w>1&&y<20&&y+h>2)++clears;}void drawPixel(int x,int y,int){if(y<minY)minY=y;if(y>maxY)maxY=y;if(x<minLogo)minLogo=x;if(x>maxLogo)maxLogo=x;}void drawFastHLine(int,int,int,int){}}tft;
struct Text{int x,y;std::string s;};std::vector<Text> textCalls;
void text(int x,int y,const char* s,uint16_t){textCalls.push_back({x,y,s});}
void footer(const char* s){assert(!strstr(s,"TAB terminal"));}
void frame(){}bool pageFresh=true,canvasReady=true;int canvas=0;uint8_t menuTextSize=1;
namespace SystemUI{unsigned invalidates=0,polls=0;void theme(uint16_t){}void poll(){++polls;}void invalidate(){++invalidates;}}
namespace CommandMenu{int selectedIndex(){return 9;}int count(){return 10;}void draw(TFT&,int*,uint16_t,uint16_t,uint8_t){}}
                                                                     
