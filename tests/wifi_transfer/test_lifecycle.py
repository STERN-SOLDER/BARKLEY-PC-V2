from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[2];source=(r/'src/transfer.cpp').read_text()
def extract(name):
 a=source.index('bool '+name+'(') if name=='poll' else source.index('void '+name+'(');i=source.index('{',a);depth=1;j=i+1
 while depth:depth+=(source[j]=='{')-(source[j]=='}');j+=1
 return source[a:j]
prefix=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <sys/time.h>
#include <algorithm>
using std::max;
uint32_t now=1000;uint32_t millis(){return now;}
struct Fake{void processNextRequest(){}void handleClient(){}}fake;Fake* dns=&fake,*http=&fake;
struct WiFiMock{int stations=0;int softAPgetStationNum(){return stations;}}WiFi;
bool running=true,urlQR=false,qrPinned=false,dashboard=false,panelFresh=true,timeArrived=false;uint32_t activity=1000;int stations=-1;unsigned errors=0,qrFrames=0,catFrames=0;
enum class Phase{Idle,Receiving,Checking,Saved,Failed};Phase phase=Phase::Idle;
struct Client{bool used=false;uint32_t seen=0;}clients[2];
namespace NetworkService{void setAPStatus(bool,int){}void setBusy(bool){}void poll(){}}
namespace ClockService{int offsetMinutes(){return 0;}const char* zone(){return "UTC";}void sync(uint64_t,int,const char*){}}
void rejectUpload(const char*){++errors;phase=Phase::Failed;}
void draw(){dashboard?++catFrames:++qrFrames;}void drawPanel(){++catFrames;}void drawBattery(bool){}void stop(){running=false;}
'''
checks=r'''
int main(){assert(poll()&&!dashboard&&qrFrames==1);WiFi.stations=1;assert(poll()&&dashboard&&catFrames>=1);phase=Phase::Receiving;auto oldErrors=errors;WiFi.stations=0;assert(poll()&&!dashboard&&!urlQR&&errors==oldErrors+1&&phase==Phase::Failed);WiFi.stations=1;phase=Phase::Saved;assert(poll()&&dashboard);toggleQR();assert(!dashboard&&!urlQR&&qrPinned);toggleQR();assert(!dashboard&&urlQR);WiFi.stations=0;assert(poll()&&!dashboard&&!urlQR&&!qrPinned);toggleQR();toggleQR();assert(!dashboard);now+=600001;assert(!poll()&&!running);puts("PASS actual Transfer poll/toggle: connection→cat, disconnect→Wi-Fi QR, upload abort, URL switch, no false connected page, idle timeout");}
'''
with tempfile.TemporaryDirectory(prefix='stern-transfer-state-') as d:
 p=Path(d)/'test.cpp';p.write_text(prefix+extract('poll')+'\n'+extract('toggleQR')+checks);out=Path(d)/'test';subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1',str(p),'-o',str(out)],check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
