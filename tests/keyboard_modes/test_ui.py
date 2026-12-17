from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2];s=(r/'src/main.cpp').read_text();start=s.index('void onKey(')
def block(text,start):
 a=text.index('{',start);depth=1;j=a+1;quote=False;escape=False
 while depth:
  c=text[j]
  if quote:
   if escape:escape=False
   elif c=='\\':escape=True
   elif c=='"':quote=False
  elif c=='"':quote=True
  elif c=='{':depth+=1
  elif c=='}':depth-=1
  j+=1
 return text[start:j]
handlers='\n'.join(block(s,s.index('if(screen==Screen::'+name+')',start)) for name in ['KeyboardConfirm','KeyboardMenu'])
fixture=r'''
#include "keyboard_backend.h"
#include "key_codes.h"
#include "classic_list.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <algorithm>
size_t strlcpy(char* out,const char* in,size_t n){size_t len=strlen(in);if(n){size_t take=std::min(n-1,len);memcpy(out,in,take);out[take]=0;}return len;}
enum class Screen{KeyboardMenu,KeyboardConfirm,Keyboard,KeyboardGuide,Settings};Screen screen=Screen::KeyboardMenu;
ClassicList::State keyboardWheel,keyboardConfirmWheel;KeyboardBackend::Mode pendingKeyboardMode=KeyboardBackend::Mode::GPIO;bool dirty=false;char keyboardNotice[64]={};
struct {bool gpio=true,automatic=false,fail=false;unsigned writes=0;bool gpioRecovery(){return gpio;}bool automaticDetection(){return automatic;}bool setBackend(KeyboardBackend::Mode m){if(fail)return false;++writes;automatic=m==KeyboardBackend::Mode::Automatic;gpio=m!=KeyboardBackend::Mode::FIFO;return true;}}Keypad;
void go(Screen s){screen=s;if(s==Screen::KeyboardConfirm)keyboardConfirmWheel.reset(0);}
'''
checks=r'''
int main(){
 // Merely opening the switch and choosing No/Esc never writes a preference.
 keyboardWheel.reset(0);handle(KEY_ENTER);assert(screen==Screen::KeyboardConfirm&&keyboardConfirmWheel.cursor==0&&pendingKeyboardMode==KeyboardBackend::Mode::FIFO&&Keypad.writes==0);handle(KEY_ENTER);assert(screen==Screen::KeyboardMenu&&Keypad.writes==0);
 handle(KEY_ENTER);handle(KEY_ESC);assert(screen==Screen::KeyboardMenu&&Keypad.writes==0);
 handle(KEY_ENTER);handle(KEY_X);handle(KEY_ENTER);assert(Keypad.writes==1&&!Keypad.gpio&&screen==Screen::KeyboardMenu);
 keyboardWheel.reset(1);handle(KEY_ENTER);assert(pendingKeyboardMode==KeyboardBackend::Mode::Automatic);handle(KEY_X);handle(KEY_ENTER);assert(Keypad.automatic&&Keypad.writes==2);
 keyboardWheel.reset(1);handle(KEY_ENTER);assert(pendingKeyboardMode==KeyboardBackend::Mode::GPIO);handle(KEY_X);handle(KEY_ENTER);assert(!Keypad.automatic&&Keypad.gpio);
 keyboardWheel.reset(2);handle(KEY_ENTER);assert(screen==Screen::Keyboard);screen=Screen::KeyboardMenu;keyboardWheel.reset(3);handle(KEY_ENTER);assert(screen==Screen::KeyboardGuide);
 screen=Screen::KeyboardMenu;keyboardWheel.reset(0);Keypad.fail=true;handle(KEY_ENTER);handle(KEY_X);handle(KEY_ENTER);assert(strstr(keyboardNotice,"failed")&&Keypad.gpio);handle(KEY_ESC);assert(screen==Screen::Settings);
 puts("PASS actual Keyboard menu handlers: four actions, physical tester/instructions, manual/AUTO proposals, No selected, cancel without writes, confirmed persistence, save failure and Settings return");
}
'''
with tempfile.TemporaryDirectory(prefix='keyboard-ui-') as d:
 p=Path(d)/'test.cpp';p.write_text(fixture+'void handle(KeyCode key){'+handlers+'}\n'+checks);out=Path(d)/'test'
 subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(r/'include'),str(p),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],env=env,check=True)
                                                                              
menu=(r/'src/menu.cpp').read_text();assert '#if !CONFIG_IDF_TARGET_ESP32S3\n    {"Keyboard test", "keys"}' in menu
warning=s[s.index('case Screen::KeyboardConfirm:'):s.index('case Screen::KeyboardGuide:')]
for text in ['Keyboard input may stop working.','PuTTY','keypad gpio / keypad fifo / keypad auto','saved and survives restart','No, keep mode']:assert text in warning
assert 'KeyboardTest::input(event))go(Screen::KeyboardMenu)' in s
print('PASS built-in test moved out of S3 root; English recovery warning precedes confirmation; tester returns to Keyboard')
