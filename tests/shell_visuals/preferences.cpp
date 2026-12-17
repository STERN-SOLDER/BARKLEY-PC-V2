#include "Arduino.h"
#include "preference_groups.h"
#include "system_settings.h"
#include "network_service.h"
#include <set>
constexpr uint16_t TFT_BLACK=0;
std::string output,heading;bool canvasReady=true,pageFresh=true,bootAnimation=true;
int settingsGroup=-1,settingsIndex=0;uint8_t theme=0,menuTextSize=1;uint16_t bright=0xfe60,muted=0x9300;char preferenceNotice[55]={};
struct {const char* name;}themes[]={{"Original gold"}};
struct Draw{void fillRect(int,int,int,int,int){}}canvas,tft;
void title(const char* s){heading=s;}void beginCanvas(){output.clear();}void canvasText(int,int,const char* s,int,int=1,int=0){output+=s;output+='\n';}void presentCanvas(int,int){}
void text(int,int,const char* s,int,int=1,int=0){output+=s;output+='\n';}void footer(const char*){}
namespace SystemSettings{Config c;const Config& get(){return c;}}
namespace NetworkService{State n;const State& state(){return n;}}
                                                                                  
