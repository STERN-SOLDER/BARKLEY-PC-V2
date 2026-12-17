from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[2];s=(r/'src/main.cpp').read_text()
def extract(name,ret='void'):
 a=s.index(ret+' '+name+'(');i=s.index('{',a);depth=1;j=i+1
 while depth:depth+=(s[j]=='{')-(s[j]=='}');j+=1
 return s[a:j]+'\n'
prefix=r'''
#include "shell_console.h"
#include "keyboard_backend.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <deque>
#include <string>
#include <vector>
#include <algorithm>
std::vector<std::string> calls;bool displayOn=true,transfer=false,sleeping=false,capture=false,testing=false,hw=false,keyboardOK=true;unsigned resets=0,keyboardBegins=0,fallbacks=0,saves=0;
struct SerialMock{std::deque<char> input;std::string text;void println(const char* s){text+=s;text+='\n';}void print(const char* s){text+=s;}void write(uint8_t c){text+=char(c);}void printf(const char* f,...){char b[512];va_list a;va_start(a,f);vsnprintf(b,sizeof(b),f,a);va_end(a);text+=b;}void flush(){calls.push_back("serial-flush");}int available(){return input.size();}char read(){char c=input.front();input.pop_front();return c;}}Serial;
int digitalRead(int){return 1;}
struct WireMock{uint8_t reg=0;bool fail=false;void beginTransmission(uint8_t a){assert(a==0x34);}void write(uint8_t r){reg=r;}int endTransmission(bool){return fail?2:0;}uint8_t requestFrom(uint8_t,uint8_t){return 1;}int read(){return reg==1?1:reg==0x1d?15:reg==0x1e||reg==0x24?63:0;}}Wire;
struct {bool gpio=false;bool gpioRecovery(){return gpio;}KeyboardBackend::Mode mode=KeyboardBackend::Mode::GPIO;KeyboardBackend::Mode backendMode(){return mode;}bool automaticDetection(){return mode==KeyboardBackend::Mode::Automatic;}const char* backendStatus(){return "Manual selection";}bool setBackend(KeyboardBackend::Mode m){mode=m;gpio=m==KeyboardBackend::Mode::GPIO;return begin();}bool setGPIORecovery(bool v){return setBackend(v?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO);}bool ready(){return keyboardOK;}uint8_t address(){return 0x34;}const char* inputModeName(){return "DEFAULT";}bool begin(){calls.push_back("keyboard-begin");++keyboardBegins;return keyboardOK;}void prepareHandoff(){calls.push_back("keyboard-handoff");}}Keypad;
namespace MatrixProbe{bool running=false;unsigned starts=0,stops=0;bool active(){return running;}bool start(){++starts;return running=true;}void stop(bool=true){++stops;running=false;}}
namespace S3Board{void cancelMenuHaptic(){calls.push_back("haptic-off");}}
namespace StatusLED{void sleepOff(){calls.push_back("led-off");}}
namespace Transfer{bool active(){return transfer;}void stop(){calls.push_back("transfer-abort");transfer=false;}}
namespace SleepService{bool active(){return sleeping;}void cancel(){calls.push_back("cancel-sleep");sleeping=false;}}
namespace HardwareTest{bool active(){return hw;}void close(){calls.push_back("hardware-close");hw=false;}}
namespace BoardDiagnostics{bool activeTest(){return testing;}bool inputCapture(){return capture;}bool command(const char* s){if(!strcmp(s,"diag stop")){calls.push_back("diag-stop");capture=testing=false;return true;}return false;}}
namespace SystemUI{bool serialCommand(const char*){return false;}}
struct {void restart(){calls.push_back("restart");++resets;}}ESP;
enum class Screen{Commands,Settings};Screen screen=Screen::Commands;void saveSettings(){calls.push_back("save-settings");++saves;}bool displaysReady(){return displayOn;}void go(Screen s){calls.push_back("menu");screen=s;}
void processCommand(const char*){++fallbacks;}
constexpr unsigned COMMAND_CHARS=32;constexpr unsigned SERIAL_CHARS=95;char serialCommand[SERIAL_CHARS+1]={};size_t serialLength=0;
'''
checks=r'''
void send(const char* s,bool ui=false){for(;*s;++s)Serial.input.push_back(*s);for(int n=0;Serial.available()&&n<10;++n)pollSerial(ui);}
int main(){using namespace ShellConsole;for(const char* s:{"reboot","rst"," REBOOT ","\tRST\r\n"})assert(parse(s)==Action::Reboot);for(const char* s:{"","reboot now","rebootx","[UART RX OK] reboot","[ENCODER NAV] X","reset settings","a reboot","rst blah"})assert(parse(s)==Action::None);
 assert(parse("keypad reset")==Action::KeypadReset&&parse("  KEYPAD   STATUS ")==Action::KeypadStatus);
 send("reboot\r\n");assert(resets==1&&fallbacks==0);assert(calls[calls.size()-3]=="keyboard-handoff"&&calls[calls.size()-2]=="serial-flush"&&calls.back()=="restart");
 calls.clear();displayOn=false;transfer=sleeping=capture=testing=hw=true;screen=Screen::Settings;send(" rst \n");assert(resets==2&&saves==1&&!transfer&&!sleeping&&!capture&&!testing&&!hw);assert(std::find(calls.begin(),calls.end(),"transfer-abort")!=calls.end());
 auto before=resets;send("[ENCODER NAV] X\r\n");send("[UART RX OK] reboot\r\n");send("reboot now\n");assert(resets==before);
 send("rebootXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\n");assert(resets==before&&Serial.text.find("Command too long")!=std::string::npos);
 calls.clear();displayOn=true;sleeping=capture=testing=true;send("keypad reset\r\n");assert(keyboardBegins==1&&resets==before&&!sleeping&&!capture&&!testing&&screen==Screen::Commands);assert(Serial.text.find("setup verified")!=std::string::npos);
 auto beginCount=keyboardBegins;Wire.fail=true;send("keypad status\n");assert(keyboardBegins==beginCount&&Serial.text.find("I2C READ FAILED")!=std::string::npos);Wire.fail=false;
 keyboardOK=false;send("keypad reset\n");assert(keyboardBegins==2&&Serial.text.find("setup FAILED")!=std::string::npos&&resets==before);
 transfer=true;send("keypad test\n");assert(MatrixProbe::starts==0);transfer=false;sleeping=capture=true;send("keypad test\r\n");assert(MatrixProbe::starts==1&&MatrixProbe::running&&!sleeping&&!capture);send("keypad status\n");assert(Serial.text.find("intentionally suspended")!=std::string::npos);send("keypad stop\n");assert(!MatrixProbe::running);
 keyboardOK=true;send("keypad gpio\n");assert(Keypad.gpioRecovery());send("keypad status\n");assert(Serial.text.find("GPIO recovery")!=std::string::npos);send("keypad fifo\n");assert(!Keypad.gpioRecovery());send("keypad auto\n");assert(Keypad.automaticDetection());assert(Serial.text.find("PuTTY")!=std::string::npos);assert(parse("keypad gpio extra")==Action::None);
 puts("PASS actual shell console + UART parser: reboot/rst with CR/LF/CRLF/case/spaces, closed-display path, cleanup/transfer abort/keyboard-handoff/flush-before-restart, settings save, exact-only matching, pasted-output/overflow rejected, keypad status/read failure/reset/capture release without MCU reset");}
'''
with tempfile.TemporaryDirectory(prefix='stern-reboot-') as d:
 p=Path(d)/'test.cpp';p.write_text(prefix+extract('keypadConsoleStatus')+extract('systemCommand','bool')+extract('pollSerial')+checks);out=Path(d)/'test';subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1', '-I'+str(r/'include'),str(p),'-o',str(out)],check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
