#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cassert>
#include <string>
#include <vector>
#include <map>
#include <deque>
#include <memory>
#include <algorithm>
#include "input_rev5.h"
using std::min;using std::max;
#include <set>
#define CONFIG_IDF_TARGET_ESP32S3 1
#define LOW 0
#define HIGH 1
#define SET_LOOP_TASK_STACK_SIZE(x)
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
inline uint32_t nowMs=10000;
inline uint32_t millis(){return nowMs;}inline uint32_t micros(){return nowMs*1000;}
inline int64_t esp_timer_get_time(){return int64_t(nowMs)*1000;}
inline void delay(unsigned n){nowMs+=n;}
inline size_t strlcat(char* d,const char* s,size_t n){size_t a=strlen(d),b=strlen(s);if(a<n)strncat(d,s,n-a-1);return a+b;}
inline size_t strlcpy(char* d,const char* s,size_t n){size_t len=strlen(s);if(n){size_t k=min(len,n-1);memcpy(d,s,k);d[k]=0;}return len;}
template<class T>T constrain(T v,T lo,T hi){return max(lo,min(v,hi));}
struct SerialMock {void begin(int){}void println(const char*){}void print(const char*){}template<class... T>void printf(const char*,T...){}};inline SerialMock Serial;
inline unsigned nvsWrites=0;
inline std::map<std::string,std::vector<uint8_t>> prefBlobs;
inline std::map<std::string,uint8_t> prefValues;inline bool prefFail=false;
struct Preferences {std::string ns;bool ro=true;bool begin(const char* name,bool readOnly){ns=name;ro=readOnly;return true;}uint8_t getUChar(const char* key,uint8_t d){auto i=prefValues.find(ns+"/"+key);return i==prefValues.end()?d:i->second;}size_t putUChar(const char* key,uint8_t value){assert(!ro);if(prefFail)return 0;++nvsWrites;prefValues[ns+"/"+key]=value;return 1;}bool getBool(const char* k,bool d){return getUChar(k,d)!=0;}size_t getBytesLength(const char* k){return prefBlobs[ns+"/"+k].size();}size_t getBytes(const char* k,void* out,size_t n){auto& b=prefBlobs[ns+"/"+k];n=min(n,b.size());memcpy(out,b.data(),n);return n;}size_t putBytes(const char* k,const void* in,size_t n){if(prefFail)return 0;++nvsWrites;auto p=static_cast<const uint8_t*>(in);prefBlobs[ns+"/"+k]={p,p+n};return n;}void end(){}};
#define TFT_BLACK 0
#define TFT_WHITE 0xffff
#define SSD1306_WHITE 1
struct Gfx {
 bool overlay=false;unsigned overlayEnds=0;bool beginOverlay(){return overlay=true;}void endOverlay(){overlay=false;++overlayEnds;}void cancelOverlay(){overlay=false;}uint16_t backgroundPixel(int x,int y){return x<160?0xf81f:0x001f;}void copyBackgroundStripe(int y,int rows,uint16_t* p){for(int i=0;i<rows*320;++i)p[i]=backgroundPixel(i%320,y+i/320);}void drawOverlayPixels(int x,int y,int w,int h,uint16_t* p){++pops;drawSystemPixels(x,y,w,h,p);}
 bool indexed=false;std::string printed;unsigned images=0,gameImages=0,pops=0,clears=0,fills=0;bool swapped=false;std::vector<uint16_t> lastImage;
 std::vector<uint16_t> screen=std::vector<uint16_t>(320*240);
 void drawSystemPixels(int,int,int w,int h,uint16_t* pixels){++images;if(w==128)++pops;lastImage.assign(pixels,pixels+w*h);}
 void color(int c){if(indexed)assert(c>=0&&c<16);}
 bool getSwapBytes(){return swapped;}void setSwapBytes(bool on){swapped=on;}void pushImage(int xx,int yy,int w,int h,uint16_t* p){assert(swapped);lastImage.assign(p,p+w*h);++images;for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(xx+x>=0&&xx+x<320&&yy+y>=0&&yy+y<240)screen[(yy+y)*320+xx+x]=p[y*w+x];}
 struct Blit{int x,y,w,h;std::vector<uint16_t> pixels;};bool captureGame=false;std::vector<Blit> gameBlits;
 void pushGamePixels(int x,int y,int w,int h,uint16_t* p){++gameImages;if(captureGame)gameBlits.push_back({x,y,w,h,{p,p+w*h}});bool old=swapped;swapped=true;pushImage(x,y,w,h,p);swapped=old;}
 void setTextFont(int){}void setTextSize(int){}void setTextWrap(bool,bool=false){}void setCursor(int,int){}
 void setTextColor(int c,int b=0){color(c);color(b);}
 void print(const char* s){printed+=s;}void print(char* s){print(static_cast<const char*>(s));}void print(char c){printed+=c;}template<class T>void print(T v){printed+=std::to_string(v);}
 void fillRect(int xx,int yy,int w,int h,int c){++fills;color(c);for(int y=max(0,yy);y<min(240,yy+h);++y)for(int x=max(0,xx);x<min(320,xx+w);++x)screen[y*320+x]=c;}void drawRect(int,int,int,int,int c){color(c);}void fillScreen(int c){++clears;color(c);std::fill(screen.begin(),screen.end(),c);}
 void drawLine(int,int,int,int,int c){color(c);}void drawCircle(int,int,int,int c){color(c);}void fillCircle(int,int,int,int c){color(c);}
 void fillTriangle(int,int,int,int,int,int,int c){color(c);}void drawFastHLine(int,int,int,int c){color(c);}
 void setViewport(int,int,int,int,bool=true){}void resetViewport(){}void clearDisplay(){printed.clear();}void display(){}template<class T>void println(T x){print(x);print("\n");}
};
inline bool spriteFail=false;
inline int writeFailAfter=-1;inline int fileWrites=0;
struct TFT_eSprite:Gfx {TFT_eSprite(Gfx*){}void setColorDepth(int n){indexed=n==4;}void* createSprite(int,int){return spriteFail?nullptr:this;}
 std::map<int,int> palette;void setPaletteColor(int i,int c){palette[i]=c;}void fillSprite(int c){color(c);}void deleteSprite(){}bool pushSprite(int,int,int,int,int,int){return true;}};
inline Gfx tft,display;
inline bool screenOn=true,oledOK=true,sdCardOK=true;inline unsigned oledWrites=0;
inline bool displaysReady(){return screenOn;}inline void initDisplays(){}inline bool presentOLED(bool=false){++oledWrites;return oledOK;}
struct File {
 std::shared_ptr<std::vector<uint8_t>> bytes;std::string path;bool dir=false;size_t at=0,next=0;
 operator bool()const{return dir||bool(bytes);}bool isDirectory()const{return dir;}
 size_t size()const{return bytes?bytes->size():0;}const char* name()const{return path.c_str();}
 size_t position()const{return at;}bool seek(size_t n){if(n>size())return false;at=n;return true;}
 size_t read(uint8_t* out,size_t n){if(!bytes)return 0;n=min(n,size()-at);memcpy(out,bytes->data()+at,n);at+=n;return n;}
 size_t write(const uint8_t* p,size_t n){if(writeFailAfter>=0&&fileWrites++>=writeFailAfter)return 0;if(!bytes)return 0;if(bytes->size()<at+n)bytes->resize(at+n);memcpy(bytes->data()+at,p,n);at+=n;return n;}void flush(){}
 void close(){bytes.reset();dir=false;}File openNextFile();
};
#define FILE_READ "r"
#define FILE_WRITE "w"
struct SDMock {
 std::map<std::string,std::shared_ptr<std::vector<uint8_t>>> files;std::set<std::string> folders;bool mounted=true;bool renameFail=false;
 bool exists(const char* p){return folders.count(p)||files.count(p);}
 bool mkdir(const char* p){folders.insert(p);return true;}bool remove(const char* p){return files.erase(p)>0;}bool rename(const char* from,const char* to){if(renameFail||!files.count(from)||files.count(to))return false;files[to]=files[from];files.erase(from);return true;}
 File open(const char* p,const char* mode=FILE_READ){File f;f.path=p;if(folders.count(p))f.dir=true;else if(std::string(mode)==FILE_WRITE){f.bytes=files[p]=std::make_shared<std::vector<uint8_t>>();}else{auto i=files.find(p);if(i!=files.end())f.bytes=i->second;}return f;}
};inline SDMock SD;
inline File File::openNextFile(){if(!dir)return {};while(next<SD.files.size()){auto i=SD.files.begin();std::advance(i,next++);if(i->first.rfind(path+"/",0)!=0)continue;File f;f.path=i->first;f.bytes=i->second;return f;}return {};}
inline bool mountSD(bool=true){return sdCardOK=SD.mounted;}
namespace S3Board{void menuHaptic();}
struct KeypadMock {
 BPCInput::Engine input;std::deque<uint8_t> raw;std::deque<int> enc;
 bool begin(){input.reset();return true;}void setInputContext(BPCInput::Context c){input.setContext(c);}
 int available(){return raw.size()+enc.size();}bool readInput(BPCInput::Event& e){if(!raw.empty()){auto n=raw.front();raw.pop_front();return input.feedFIFO(n,e);}if(enc.empty())return false;int n=enc.front();enc.pop_front();bool ok=input.encoder(n,e);if(ok)S3Board::menuHaptic();return ok;}
 bool isSwitchPressed(uint8_t sw)const{return input.held(sw);}
 bool isPressed(KeyCode key){return input.legacyPressed(key);}const char* inputModeName(){return BPCInput::modeName(input.mode());}
};inline KeypadMock Keypad;
struct KeypadManager {static KeyCode legacyKey(KeyCode key){return BPCInput::legacyKey(key);}};
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_SPIRAM 4
inline void* heap_caps_malloc(size_t n,int){return malloc(n);}inline void heap_caps_free(void* p){free(p);}

inline void* heap_caps_calloc(size_t n,size_t sz,int){return calloc(n,sz);}
