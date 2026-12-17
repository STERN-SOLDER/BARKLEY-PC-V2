#include "input_rev5.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace BPCInput;
static Event down(Engine& k,int sw){Event e;assert(k.feedSwitch(sw,true,e));return e;}
static Event up(Engine& k,int sw){Event e;assert(k.feedSwitch(sw,false,e));return e;}
static Event tap(Engine& k,int sw){auto e=down(k,sw);up(k,sw);return e;}
static void mode(Engine& k,Mode m){for(int i=0;k.mode()!=m&&i<3;++i)tap(k,7);assert(k.mode()==m);}
int main(){
 Engine k;Event e;
                                                                       
 for(Context c:{Context::Default,Context::Text})for(Mode m:{Mode::Default,Mode::Letters,Mode::Numbers}){
  k.setContext(c);mode(k,m);assert(tap(k,21).key==KEY_ENTER);assert(tap(k,22).key!=KEY_ENTER);
 }
 k.reset();
 const KeyCode expected[24]={KEY_ESC,KEY_TAB,KEY_LEFT,KEY_CTRL,KEY_W,KEY_UP,KEY_DOWN,KEY_FN,KEY_E,KEY_D,KEY_RIGHT,KEY_NONE,KEY_R,KEY_F,KEY_V,KEY_SPACE,KEY_T,KEY_G,KEY_B,KEY_SHIFT,KEY_BACK,KEY_ENTER,KEY_H,KEY_N};
 for(int sw=0;sw<24;++sw){if(sw==11||sw==7)continue;e=tap(k,sw);assert(e.key==expected[sw]);assert(e.sw==sw&&e.row==sw%4&&e.col==sw/4);}
 assert(!k.feedSwitch(11,true,e)&&!k.feedSwitch(24,true,e));
 e=down(k,7);assert(e.kind==Kind::ModeChanged&&k.mode()==Mode::Letters);
 assert(!k.feedSwitch(7,true,e));assert(k.mode()==Mode::Letters);up(k,7);
 assert(tap(k,9).text=='d'&&tap(k,14).text=='v'&&tap(k,18).text=='b');
 const int extraSW[]={8,12,16,20,13,17,22,23};const char* extra="uiopjklm";
 for(int i=0;i<8;++i)assert(tap(k,extraSW[i]).text==extra[i]);
 down(k,19);assert(tap(k,20).text=='P');up(k,19);
 assert(tap(k,0).key==KEY_ESC&&tap(k,1).key==KEY_TAB);
 assert(tap(k,2).key==KEY_LEFT&&tap(k,5).key==KEY_UP&&tap(k,6).key==KEY_DOWN&&tap(k,10).key==KEY_RIGHT);
 tap(k,7);assert(k.mode()==Mode::Numbers);
 const int all[18]={0,4,8,12,16,20,1,5,9,13,17,22,2,6,10,14,18,23};
 const char* numeric="1234567890-=[];',.";const char* shifted="!@#$%^&*()_+{}:\"<>";
 for(int i=0;i<18;++i)assert(tap(k,all[i]).text==numeric[i]);
 down(k,19);for(int i=0;i<18;++i)assert(tap(k,all[i]).text==shifted[i]);up(k,19);
 assert(tap(k,15).key==KEY_SPACE&&tap(k,21).key==KEY_ENTER);
 tap(k,7);assert(k.mode()==Mode::Default);
 k.setContext(Context::Text);std::set<char> alphabet;
 for(int sw=0;sw<24;++sw){if(sw==3||sw==7||sw==11||sw==19)continue;char c=tap(k,sw).text;if(c>='a'&&c<='z')alphabet.insert(c);}
 down(k,3);e=tap(k,20);assert(e.text=='y'&&!(e.modifiers&Ctrl));alphabet.insert(e.text);
 down(k,19);assert(tap(k,20).text=='Y');up(k,19);
 e=tap(k,10);assert(e.key==KEY_C&&!e.text&&(e.modifiers&Ctrl));up(k,3);
 assert(tap(k,0).text=='q'&&tap(k,0).text=='q');                          
 assert(tap(k,20).key==KEY_BACK);
 mode(k,Mode::Letters);for(int sw:extraSW)alphabet.insert(tap(k,sw).text);assert(alphabet.size()==26);
                                                                           
 assert(tap(k,4).text=='w'&&k.mode()==Mode::Letters);
                                                                                       
 mode(k,Mode::Default);k.setContext(Context::Default);e=down(k,5);assert(e.key==KEY_UP&&k.legacyPressed(KEY_S));
 mode(k,Mode::Numbers);assert(!k.legacyPressed(KEY_S));k.setContext(Context::Text);e=up(k,5);assert(e.key==KEY_UP&&!k.legacyPressed(KEY_S));
 assert(k.encoder(-1,e)&&e.key==KEY_LEFT&&e.source==Source::Encoder&&e.sw==255&&e.delta==-1);
 k.setContext(Context::Default);assert(k.encoder(1,e)&&e.key==KEY_DOWN);
                                                           
 for(unsigned raw=0;raw<256;++raw){Engine fresh;bool got=fresh.feedFIFO(raw,e);unsigned n=raw&127;
  bool valid=n>=1&&n<=80&&(n-1)/10<4&&(n-1)%10<6&&((n-1)%10*4+(n-1)/10)!=11;
  assert(got==(valid&&bool(raw&128)));}
 unsigned rng=7;for(int i=0;i<100000;++i){rng=rng*1664525u+1013904223u;k.feedFIFO(uint8_t(rng>>24),e);}
 k.clearHeld();for(int sw=0;sw<24;++sw)assert(!k.held(sw));
 puts("PASS Rev05: 23 switches, Fn cycle/debounce, 26 letters, Ctrl+Y, all 18 numeric/Shift bindings, arrows, releases across modes, qq, encoder, 100k malformed/random FIFO inputs");
}
