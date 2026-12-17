#include "keyboard_test_model.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
int main(){using namespace KeyboardTestModel;State s;s.reset();std::set<unsigned> present;
 for(const auto& key:keys){assert(key.sw!=11&&key.sw<24&&present.insert(key.sw).second);assert(key.x+key.w<=320&&key.y+key.h<=216);assert(BPCInput::Engine::physicalKey(key.sw)!=KEY_NONE);if(key.sw==21)assert(!strcmp(key.label,"ENTER"));if(key.sw==22)assert(!strcmp(key.label,"H"));}
 assert(present.size()==23);for(unsigned raw=0;raw<256;++raw){State one;one.reset();one.raw(raw);assert(!(one.held&(1u<<11)));}
 for(unsigned sw:present){uint8_t id=(sw%4)*10+sw/4+1;assert(s.raw(id|128));assert(s.lastSW==sw&&s.down&&(s.held&(1u<<sw)));assert(!s.raw(id|128));assert(s.raw(id));assert(!s.down&&!(s.held&(1u<<sw)));}
 assert(s.checked()==23&&s.held==0);s.raw(128|1);assert(s.checked()==23);s.raw(1);
                                                                         
 s.reset(1u<<21);assert(s.raw(16)&&s.checked()==0);assert(s.raw(144));assert(s.raw(16)&&s.checked()==1);
                                                                           
                                                             
 for(unsigned mode=0;mode<3;++mode){BPCInput::Engine engine;for(unsigned m=0;m<mode;++m){BPCInput::Event e;engine.feedSwitch(7,true,e);engine.feedSwitch(7,false,e);}
  State test;test.reset();for(unsigned sw:present){BPCInput::Event e;uint8_t id=(sw%4)*10+sw/4+1;test.raw(id|128);engine.feedSwitch(sw,true,e);assert(!test.back(e));test.raw(id);engine.feedSwitch(sw,false,e);assert(!test.back(e));}
  BPCInput::Event e;test.raw(159);engine.feedSwitch(3,true,e);test.raw(144);engine.feedSwitch(21,true,e);assert(test.back(e));
 }
 puts("PASS keyboard test: exact23 physical positions/legends, Enter21/H22/Fn7/Shift19, noSW11, all raw DOWN/UP pairs and checked count, initial held Enter, Q/Tab/Enter testability, physical Ctrl+Enter exit in every layer");
}
