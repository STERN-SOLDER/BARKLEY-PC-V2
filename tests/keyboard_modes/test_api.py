from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2];source=(r/'src/transfer.cpp').read_text()
def extract(name,ret):
 a=source.index(ret+' '+name+'(');i=source.index('{',a)+1;depth=1;quote=False;escape=False;j=i
 while depth:
  c=source[j]
  if quote:
   if escape:escape=False
   elif c=='\\':escape=True
   elif c=='"':quote=False
  elif c=='"':quote=True
  elif c=='{':depth+=1
  elif c=='}':depth-=1
  j+=1
 return source[a:j]+'\n'
fixture=r'''
#include "keyboard_backend.h"
#include <string>
#include <vector>
#include <cassert>
#include <cstring>
#include <utility>
#include <cstdio>
struct String:std::string{using std::string::string;String(const std::string& s):std::string(s){}};
String operator+(const String& a,const String& b){return String(std::string(a)+std::string(b));}String operator+(const char* a,const String& b){return String(std::string(a)+std::string(b));}String operator+(const String& a,const char* b){return String(std::string(a)+std::string(b));}
String quote(const char* s){return String("\"")+s+"\"";}
unsigned activity=0;unsigned millis(){return 42;}enum{HTTP_GET,HTTP_POST};
struct Server{int verb=HTTP_GET,status=0;String response;std::vector<std::pair<String,String>> fields;int method(){return verb;}int args(){return fields.size();}bool hasArg(const char* name){for(auto& f:fields)if(f.first==name)return true;return false;}String arg(const char* name){for(auto& f:fields)if(f.first==name)return f.second;return "";}void sendHeader(const char*,const char*){}void send(int n,const char*,const String& s){status=n;response=s;}}server,*http=&server;
void reply(int n,const char* text){server.status=n;server.response=text;}bool auth=true;bool requireAuth(){if(!auth)reply(403,"Unauthorized");return auth;}
enum class Phase{Idle,Receiving,Checking,Saved};Phase phase=Phase::Idle;
namespace MatrixProbe{bool running=false;bool active(){return running;}}
namespace SleepService{bool running=false;bool active(){return running;}}
struct {KeyboardBackend::Mode mode=KeyboardBackend::Mode::GPIO;unsigned writes=0;bool failSave=false,failSetup=false;KeyboardBackend::Mode backendMode(){return mode;}bool automaticDetection(){return mode==KeyboardBackend::Mode::Automatic;}bool gpioRecovery(){return mode==KeyboardBackend::Mode::GPIO;}bool ready(){return !failSetup;}bool detectingBackend(){return automaticDetection();}const char* backendStatus(){return automaticDetection()?"Checking FIFO":"Manual selection";}bool setBackend(KeyboardBackend::Mode m){if(failSave)return false;mode=m;++writes;return !failSetup;}}Keypad;
'''
checks=r'''
int main(){
 keyboardRequest();assert(server.status==200&&server.response.find("\"mode\":\"gpio\"")!=std::string::npos&&server.response.find("keypad gpio")!=std::string::npos);
 server.verb=HTTP_POST;
 for(const char* mode:{"gpio","fifo","auto"}){server.fields={{"mode",mode},{"confirm","1"}};keyboardRequest();assert(server.status==200);assert(std::string(KeyboardBackend::value(Keypad.mode))==mode);}
 unsigned before=Keypad.writes;auto saved=Keypad.mode;
 for(auto fields:std::vector<std::vector<std::pair<String,String>>>{{{"mode","gpio"}},{{"mode","gpio"},{"confirm","0"}},{{"mode","invalid"},{"confirm","1"}},{{"mode","gpio"},{"confirm","1"},{"extra","x"}},{{"wrong","gpio"},{"confirm","1"}}}){server.fields=fields;keyboardRequest();assert(server.status==400&&Keypad.writes==before&&Keypad.mode==saved);}
 server.fields={{"mode","gpio"},{"confirm","1"}};
 for(auto p:{Phase::Receiving,Phase::Checking}){phase=p;keyboardRequest();assert(server.status==409&&Keypad.writes==before);}phase=Phase::Idle;
 MatrixProbe::running=true;keyboardRequest();assert(server.status==409);MatrixProbe::running=false;
 SleepService::running=true;keyboardRequest();assert(server.status==409);SleepService::running=false;
 auth=false;keyboardRequest();assert(server.status==403&&Keypad.writes==before);server.verb=HTTP_GET;keyboardRequest();assert(server.status==403);auth=true;server.verb=HTTP_POST;
 Keypad.failSave=true;keyboardRequest();assert(server.status==500&&Keypad.mode==saved&&Keypad.writes==before);Keypad.failSave=false;
 Keypad.failSetup=true;keyboardRequest();assert(server.status==500&&Keypad.mode==KeyboardBackend::Mode::GPIO);server.verb=HTTP_GET;keyboardRequest();assert(server.status==200&&server.response.find("\"ready\":false")!=std::string::npos);
 puts("PASS actual keyboard GET/POST: GPIO/FIFO/AUTO, confirmation token, auth, malformed/missing/extra params, upload/test/sleep isolation, NVS failure preserves selection, setup failure remains accurately readable");
}
'''
with tempfile.TemporaryDirectory(prefix='keyboard-api-') as d:
 p=Path(d)/'test.cpp';p.write_text(fixture+extract('keyboardJSON','String')+extract('keyboardRequest','void')+checks);out=Path(d)/'test'
 subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(r/'include'),str(p),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],env=env,check=True)
