from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2];s=(r/'src/transfer.cpp').read_text()
def extract(name,ret):
 a=s.index(ret+' '+name+'(');i=s.index('{',a)+1;depth=1;quoted=False;escape=False
 j=i
 while depth:
  c=s[j]
  if quoted:
   if escape:escape=False
   elif c=='\\':escape=True
   elif c=='"':quoted=False
  elif c=='"':quoted=True
  elif c=='{':depth+=1
  elif c=='}':depth-=1
  j+=1
 return s[a:j]+'\n'
fixture=r'''
#include <string>
#include <vector>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <utility>
#include "system_settings.h"
struct String:std::string{using std::string::string;String(const std::string& s):std::string(s){}String(unsigned n):std::string(std::to_string(n)){}String(uint8_t n):String(unsigned(n)){};};
String operator+(const String& a,const String& b){return String(std::string(a)+std::string(b));}String operator+(const char* a,const String& b){return String(std::string(a)+std::string(b));}String operator+(const String& a,const char* b){return String(std::string(a)+std::string(b));}
namespace SystemSettings{Config c;bool fail=false;unsigned writes=0;const Config& get(){return c;}bool apply(const Config& next){if(fail)return false;c=next;++writes;return true;}uint32_t revision(){return writes;}const char* idleName(uint8_t){return "Effect";}}
namespace S3Board{bool displaySupplyEnabled(){return true;}bool physicalDisplaySupplyEnabled(){return true;}bool screenOffByButton(){return false;}}
namespace ShellSounds {struct Config{uint8_t enabled=1,volume=35;};Config saved;bool fail=false;Config config(){return saved;}bool configure(Config c){if(fail)return false;saved=c;return true;}}
namespace SharedAudio {uint8_t level=50;bool fail=false;uint8_t volume(){return level;}bool setVolume(uint8_t value){if(fail)return false;level=value;return true;}}

namespace UITheme{struct T{const char* name;unsigned light,dim;};const unsigned COUNT=12;T themes[12]={{"Test",65000,32000}};}
String quote(const char* p){return String("\"")+String(p?p:"")+String("\"");}
unsigned millis(){return 100;}unsigned activity=0;bool authorized=true;bool requireAuth(){return authorized;}
enum class Phase{Idle,Receiving,Checking};Phase phase=Phase::Idle;enum{HTTP_GET,HTTP_POST};
struct HTTP{int verb=HTTP_GET,status=0;std::vector<std::pair<String,String>> fields;String response;int method(){return verb;}int args(){return fields.size();}String argName(int i){return fields[i].first;}String arg(int i){return fields[i].second;}void sendHeader(const char*,const char*){}void send(int code,const char*,String body){status=code;response=body;}}server,*http=&server;
void reply(int code,const char* msg){server.status=code;server.response=msg;}
bool decimal(const String& s,uint64_t& n){if(s.empty())return false;n=0;for(char c:s){if(c<'0'||c>'9'||n>100000)return false;n=n*10+c-'0';}return true;}
'''
checks=r'''
int main(){const char* names[]={"theme","menuSize","splash","haptics","hapticLevel","ledLevel","encoderReversed","chargeCeiling","idleLED","energySaving","wifiEnabled","buttonHaptics"};const char* values[]={"11","2","0","0","5","1","1","90","4","1","1","0"};
 server.verb=HTTP_GET;preferenceRequest();assert(server.status==200);for(auto n:names)assert(server.response.find(String("\"")+n+"\":")!=std::string::npos);
 server.verb=HTTP_POST;for(int i=0;i<12;++i){server.fields={{names[i],values[i]}};preferenceRequest();assert(server.status==200);}
 assert(SystemSettings::c.theme==11&&SystemSettings::c.menuSize==2&&SystemSettings::c.hapticLevel==5&&SystemSettings::c.ledLevel==1&&SystemSettings::c.encoderReversed&&SystemSettings::c.chargeCeiling==90&&SystemSettings::c.energySaving&&SystemSettings::c.wifiEnabled);
 for(auto pair:std::vector<std::pair<String,String>>{{"effectsEnabled","0"},{"effectsVolume","65"},{"mediaVolume","25"}}){server.fields={pair};preferenceRequest();assert(server.status==200);}
 assert(!ShellSounds::saved.enabled&&ShellSounds::saved.volume==65&&SharedAudio::level==25);
 for(auto pair:std::vector<std::pair<String,String>>{{"effectsEnabled","2"},{"effectsVolume","101"},{"mediaVolume","101"}}){server.fields={pair};preferenceRequest();assert(server.status==400);}
 ShellSounds::fail=true;server.fields={{"effectsEnabled","1"}};preferenceRequest();assert(server.status==500&&!ShellSounds::saved.enabled);ShellSounds::fail=false;
 SharedAudio::fail=true;server.fields={{"mediaVolume","0"}};preferenceRequest();assert(server.status==500&&SharedAudio::level==25);SharedAudio::fail=false;
 auto before=SystemSettings::c;unsigned writes=SystemSettings::writes;
 for(auto pair:std::vector<std::pair<String,String>>{{"theme","12"},{"menuSize","0"},{"menuSize","3"},{"hapticLevel","0"},{"ledLevel","6"},{"chargeCeiling","81"},{"encoderReversed","2"},{"wifiEnabled","true"},{"haptics","256"},{"buttonHaptics","2"},{"hall","0"}}){server.fields={pair};preferenceRequest();assert(server.status==400&&SystemSettings::writes==writes&&!memcmp(&before,&SystemSettings::c,sizeof(before)));}
 server.fields={{"theme","0"},{"ledLevel","7"}};preferenceRequest();assert(server.status==400&&!memcmp(&before,&SystemSettings::c,sizeof(before)));
 SystemSettings::fail=true;server.fields={{"theme","0"}};preferenceRequest();assert(server.status==500&&!memcmp(&before,&SystemSettings::c,sizeof(before)));SystemSettings::fail=false;
 phase=Phase::Receiving;preferenceRequest();assert(server.status==409);phase=Phase::Idle;authorized=false;writes=SystemSettings::writes;preferenceRequest();assert(SystemSettings::writes==writes);
 puts("PASS actual preferences GET/POST: all12 fields, valid values, range/unknown/read-only controls, atomic multi-field rejection, save failure retains values, transfer-busy and authentication gates");}
'''
with tempfile.TemporaryDirectory(prefix='wheel-prefs-') as d:
 p=Path(d)/'test.cpp';p.write_text(fixture+extract('preferencesJSON','String')+extract('preferenceRequest','void')+checks);exe=Path(d)/'test'
 subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'include'),str(p),'-o',str(exe)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe)],env=env,check=True)
