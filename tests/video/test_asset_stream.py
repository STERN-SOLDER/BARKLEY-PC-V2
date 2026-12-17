from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2];s=(r/'src/transfer.cpp').read_text(encoding='utf-8');a=s.index('void serveYield(');b=s.index('\nbool authorized()',a);fn=s[a:b]
prefix=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <memory>
#include <cstdint>
using std::size_t;
unsigned now=100,activity=0,polls=0,closes=0,replies=0,code=0;bool sdCardOK=true,exists=true,dir=false,oom=false,readFail=false,disconnect=false;
bool useFlash=true,corruptFlash=false;
uint32_t millis(){return now;}void delay(unsigned){++now;}
namespace AppIO {struct Workspace{std::vector<uint8_t> bytes=std::vector<uint8_t>(4096);explicit operator bool()const{return !oom;}size_t capacity()const{return bytes.size();}uint8_t* data(){return bytes.data();}};}
namespace S3Board {void poll(){++polls;}}
namespace ConverterAssets {
 struct Asset{uint32_t bytes=50000;};
 bool find(const char*,Asset&){return useFlash;}
 bool verify(const Asset&,void*,size_t,void(*yield)()){yield();return !corruptFlash;}
 bool read(const Asset&,uint32_t at,uint8_t* out,size_t bytes){if(readFail&&at>4096)return false;for(size_t i=0;i<bytes;++i)out[i]=uint8_t(at+i);return true;}
}
struct File {size_t at=0;bool opened=false;explicit operator bool()const{return opened&&exists;}bool isDirectory(){return dir;}size_t size()const{return 50000;}size_t read(uint8_t* p,size_t n){if(readFail&&at>4096)return 0;for(size_t i=0;i<n;++i)p[i]=uint8_t(at+i);at+=n;return n;}void close(){++closes;opened=false;}};
#define FILE_READ "r"
struct {File open(const char* p,const char*){assert(std::string(p)=="/web/converter/ffmpeg-core.wasm");File file;file.opened=true;return file;}}SD;
struct Client {struct State{bool on=true;std::vector<uint8_t> bytes;};std::shared_ptr<State> state=std::make_shared<State>();bool connected(){return state->on;}size_t write(uint8_t* p,size_t n){if(disconnect&&state->bytes.size()>5000){state->on=false;return 0;}n=std::min(n,size_t(333));state->bytes.insert(state->bytes.end(),p,p+n);return n;}void stop(){state->on=false;}};
struct HTTP {Client c;size_t length=0;void sendHeader(const char*,const char*){}void setContentLength(size_t n){length=n;}void send(unsigned c,const char*,const char*){code=c;}Client client(){return c;}}web;HTTP* http=&web;
void reply(unsigned c,const char*){++replies;code=c;}
'''
checks=r'''
int main(){
 converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==200&&web.length==50000&&web.c.state->bytes.size()==50000&&polls>=12);
 for(size_t i=0;i<50000;++i)assert(web.c.state->bytes[i]==uint8_t(i));
 sdCardOK=false;web.c=Client{};converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==200&&web.c.state->bytes.size()==50000);
 corruptFlash=true;converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==503);corruptFlash=false;
 useFlash=false;converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==503);
 sdCardOK=true;exists=false;converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==503);
 exists=true;oom=true;converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==503);oom=false;
 web.c=Client{};converterAsset("ffmpeg-core.wasm","application/wasm");assert(code==200&&web.c.state->bytes.size()==50000);
 for(bool flash:{false,true}){useFlash=flash;web.c=Client{};readFail=true;converterAsset("ffmpeg-core.wasm","application/wasm");assert(!web.c.connected()&&web.c.state->bytes.size()<50000);readFail=false;}
 disconnect=true;web.c=Client{};converterAsset("ffmpeg-core.wasm","application/wasm");assert(!web.c.connected());
 puts("PASS actual converter HTTP streamer: flash without microSD, fixed SD fallback, bounded workspace/partial writes/power polling, corrupt pack/missing card/asset/OOM/read/disconnect failures");
}
'''
with tempfile.TemporaryDirectory(prefix='stern-assets-') as d:
 p=Path(d)/'test.cpp';p.write_text(prefix+fn+checks);exe=Path(d)/'test';subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1',str(p),'-o',str(exe)],check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe)],check=True,env=env)
