from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2];s=(r/'src/transfer.cpp').read_text()
def extract(signature):
 a=s.index(signature);start=s.index('{',a);depth=1;i=start+1;quote=None;escape=False
 while depth:
  c=s[i]
  if quote:
   if escape:escape=False
   elif c=='\\':escape=True
   elif c==quote:quote=None
  elif c in ['"',"'"]:quote=c
  elif c=='{':depth+=1
  elif c=='}':depth-=1
  i+=1
 return s[a:i]+'\n'
prefix=r'''
#include "SD.h"
#include "sd_apps.h"
#include "file_path.h"
#include "json_string.h"
#include <map>
#include <cassert>
#include <fstream>
#include <vector>
#include "../../src/sd_store.cpp"
#include "../../src/sd_apps.cpp"
unsigned now=100,activity=0;unsigned millis(){return ++now;}
namespace ShellSounds {enum class Effect{Cancel,Success};std::vector<Effect> effects;void play(Effect e){effects.push_back(e);}void poll(){}}
struct {bool active(){return false;}}removal;
enum class Phase{Idle,Receiving,Checking,Saved,Failed};Phase phase=Phase::Idle;
bool uploadOK=false,progressStream=false,uploadFeedback=false,sdCardOK=true,storageReady=true,appUpload=false,musicUpload=false,bmpUpload=false,genericUpload=false,hashing=false,dashboard=false,qrPinned=false,panelFresh=false;
int uploadParts=0;uint8_t sentPercent=255,storePass=0,panelPercent=0;uint32_t storePrevious=0,received=0,expectedSize=0;
constexpr uint32_t MAX_FILE=512*1024*1024,MAX_MUSIC=32*1024*1024;File uploadFile;String uploadError,targetPath,expectedHash,panelClient,panelFile;mbedtls_sha256_context uploadHash;
enum{UPLOAD_FILE_START,UPLOAD_FILE_WRITE,UPLOAD_FILE_END,UPLOAD_FILE_ABORTED};
struct HTTPUpload{int status=0;size_t currentSize=0;uint8_t* buf=nullptr;};
struct HTTP{HTTPUpload current;std::map<String,String> args,headers;bool on=true;String response;int code=0;
 HTTPUpload& upload(){return current;}String arg(const char* k){return args[k];}String header(const char* k){return headers[k];}
 struct Client {bool* on;bool connected(){return *on;}};Client client(){return {&on};}
 void sendHeader(const char*,const char*){}void setContentLength(int){}void send(int c,const char*,const char*){code=c;}void sendContent(const String& s){response+=s;}
}server,*http=&server;
constexpr int CONTENT_LENGTH_UNKNOWN=-1;
String quote(const String& x){return JSONString::quote(x);}bool authorized(){return server.headers["X-BPC-Token"]=="token";}
const char* directory(const String& kind){return kind=="app"?"/apps":kind=="music"?"/music":kind=="image"?"/images":nullptr;}
void drawPanel(bool=false){}void rememberClient(const String&){}String clientName(const String& s){return s;}
void streamProgress(const char*,bool final=false);
bool validHash(const String& s){if(s.size()!=64)return false;for(char c:s)if(!isxdigit(c))return false;return true;}
bool decimal(const String& s,uint64_t& n){if(s.empty())return false;n=0;for(char c:s){if(c<'0'||c>'9')return false;n=n*10+c-'0';}return true;}
'''
checks=r'''
std::vector<uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void send(const char* kind,const char* name,std::vector<uint8_t> bytes,bool fail=false,bool disconnected=false,bool wrongHash=false){
 clearUpload();server=HTTP{};phase=Phase::Idle;uploadParts=0;server.args={{"kind",kind},{"name",name},{"path",name},{"replace","1"}};server.headers={{"X-BPC-Token","token"},{"X-BPC-Progress","1"},{"X-BPC-Client","Native test"},{"X-File-Size",String(unsigned(bytes.size()))}};
 uint8_t sha[32];char digest[65];mbedtls_sha256_context h;mbedtls_sha256_init(&h);mbedtls_sha256_starts_ret(&h,0);mbedtls_sha256_update_ret(&h,bytes.data(),bytes.size());mbedtls_sha256_finish_ret(&h,sha);for(int i=0;i<32;++i)snprintf(digest+2*i,3,"%02x",sha[i]);server.headers["X-Content-SHA256"]=wrongHash?String(64,'0'):String(digest);
 server.current.status=UPLOAD_FILE_START;upload();assert(uploadOK);
 for(size_t at=0;at<bytes.size();at+=4096){server.current.status=UPLOAD_FILE_WRITE;server.current.buf=bytes.data()+at;server.current.currentSize=std::min(size_t(4096),bytes.size()-at);upload();assert(uploadOK&&panelPercent<=90);}
 Mock::writeFail=fail;server.on=!disconnected;server.current.status=UPLOAD_FILE_END;upload();Mock::writeFail=false;
 streamProgress(uploadOK?"Saved to microSD":"Transfer failed",true);
 assert(panelPercent<100||phase==Phase::Saved);assert(uploadOK==(!fail&&!disconnected&&!wrongHash));
 if(uploadOK){assert(server.response.find("\"percent\":100")==std::string::npos||phase==Phase::Saved);assert(server.response.find("\"ok\":true")!=std::string::npos);assert(ShellSounds::effects.back()==ShellSounds::Effect::Success);}
 else{assert(panelPercent<100);assert(ShellSounds::effects.back()==ShellSounds::Effect::Cancel);}
}
int main(int argc,char** argv){assert(argc==4);Mock::root=argv[1];std::filesystem::create_directories(Mock::root/"apps");std::filesystem::create_directories(Mock::root/"music");std::filesystem::create_directories(Mock::root/"images");
 auto app=read(argv[2]),music=read(argv[3]);send("app","mp3_player.bin",app);assert(SD.exists("/apps/mp3_player.sha256"));const auto original=std::filesystem::file_size(Mock::root/"apps/mp3_player.bin");
 send("music","tone.mp3",music);send("image","photo.raw",std::vector<uint8_t>(153600));send("file","/data.bin",std::vector<uint8_t>(30000,42));send("file","/empty.txt",{});
 send("file","/data.bin",std::vector<uint8_t>(30000,99),true);assert(std::filesystem::file_size(Mock::root/"data.bin")==30000);File f=SD.open("/data.bin");uint8_t v=0;assert(f.read(&v,1)==1&&v==42);f.close();
 send("file","/not_committed.bin",std::vector<uint8_t>(2000),false,true);assert(!SD.exists("/not_committed.bin"));
 send("app","mp3_player.bin",app,false,false,true);assert(std::filesystem::file_size(Mock::root/"apps/mp3_player.bin")==original);
 puts("PASS production upload handler+SDStore+BIN verifier: actual app/MP3/RAW/generic/empty files, auth/size/SHA, streamed verification+two commit hashes,100 only after commit, failed journal preserves old file, disconnect before commit, bad SHA cancels without replacing app");
}
'''
                                                                           
code=prefix+''.join(extract(name) for name in ['void clearUpload()','void rejectUpload(','void streamProgress(const char* stage,bool final){','void beginProgress()','void observeApp(','void observeStore(uint32_t done,uint32_t total){','void upload()'])+checks
with tempfile.TemporaryDirectory(prefix='stern-http-upload-') as d:
 p=Path(d)/'test.cpp';p.write_text(code);exe=Path(d)/'test'
 cmd=['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-Wno-deprecated-declarations','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/transfer/mocks'),'-I'+str(r/'tests/files/mocks'),'-I'+str(r/'tests/app_loader/mocks'),'-I'+str(r/'tests/transfer'),'-I'+str(r/'include'),str(p),'-lcrypto','-o',str(exe)]
 subprocess.run(cmd,check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe),str(Path(d)/'sd'),str(r/'SD_CARD_S3/apps/mp3_player.bin'),str(r/'assets/sounds/enc.mp3')],check=True,env=env)
