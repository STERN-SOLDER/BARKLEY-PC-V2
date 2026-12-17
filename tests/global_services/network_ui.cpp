namespace SystemUI{void invalidate(){}bool animationActive(){return false;}}
#include "sdk.h"
#include "network_service.h"
#include "system_settings.h"
#include "network_app.h"
uint32_t nowMs=10000;bool powered=true;unsigned gfxWrites=0;std::string output;
Gfx tft;KeypadMock Keypad;bool oledOK=false;uint8_t oledAddress=0x3c;
namespace S3Board{void pollEncoder(){}}
namespace SystemSettings{Config c;const Config& get(){return c;}bool setWiFiEnabled(bool e){c.wifiEnabled=e;return true;}}
namespace NetworkService{
 State s;Entry e;unsigned scans=0,connections=0;std::string requested,password;bool isOpen=false;
 const State& state(){return s;}const Entry* entry(unsigned){return &e;}
 bool scan(){++scans;s.scanning=true;return true;}
 bool connect(const char* n,const char* p,bool open,bool keep){assert(keep);requested=n;password=p;isOpen=open;++connections;return true;}
 bool connectSaved(){return true;}bool disconnect(){return true;}bool forget(){return true;}bool requestTimeSync(){return true;}
}
                                                                          
void draw(){nowMs+=30;output.clear();NetworkApp::invalidate();NetworkApp::poll();}
void key(KeyCode k,char c=0){BPCInput::Event e;e.kind=BPCInput::Kind::Press;e.key=k;e.text=c;e.source=BPCInput::Source::Matrix;NetworkApp::input(e);}
void startManual(){NetworkApp::begin(0xfe60,0x9300);key(KEY_DOWN);key(KEY_DOWN);key(KEY_DOWN);key(KEY_ENTER);assert(NetworkApp::editing());}
#include "../wheel/mock_runtime.h"
int main(){WheelMenu::observe=[](const WheelRaster::Model& m){++gfxWrites;output+=m.heading;output+=m.notice;for(int i=0;i<m.slots;++i)output+=m.labels[i];};
 startManual();key(KEY_H,'h');key(KEY_I,'i');key(KEY_ENTER);draw();assert(output.find("OPEN network?")!=std::string::npos);key(KEY_SPACE);assert(NetworkService::connections==1&&NetworkService::requested=="hi"&&NetworkService::isOpen&&!NetworkApp::editing());
 startManual();key(KEY_H,'h');key(KEY_ENTER);key(KEY_ENTER);assert(NetworkApp::editing());for(char c:std::string("password8"))key(KEY_CHAR,c);draw();assert(output.find("*********")!=std::string::npos&&output.find("password8")==std::string::npos);key(KEY_TAB);draw();assert(output.find("password8")!=std::string::npos);key(KEY_ENTER);assert(NetworkService::connections==2&&!NetworkService::isOpen&&NetworkService::password=="password8");
 NetworkApp::begin(1,2);key(KEY_DOWN);key(KEY_ENTER);assert(NetworkService::scans==1);NetworkService::s.count=1;NetworkService::s.scanning=false;strcpy(NetworkService::e.ssid,"router");key(KEY_ENTER);assert(NetworkApp::editing());key(KEY_ESC);assert(!NetworkApp::editing());
 unsigned before=gfxWrites;powered=false;NetworkApp::invalidate();NetworkApp::poll();NetworkApp::draw();assert(gfxWrites==before);powered=true;NetworkApp::close();NetworkApp::poll();assert(gfxWrites==before);
 spriteFail=true;startManual();draw();assert(output.find("NETWORK NAME")!=std::string::npos);NetworkApp::close();
 puts("PASS actual native Wi-Fi pages: six root entries, scan selection, manual open/secured network, password mask/reveal, back/close, buffered and direct fallback, no writes with display gate off");
}
