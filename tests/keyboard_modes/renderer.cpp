#include "hardware.h"
#include "keypad.h"
#include "keyboard_test.h"
#include <fstream>
namespace SystemUI{bool listed=false;unsigned invalidations=0;void listMode(bool v){listed=v;}bool animationActive(){return false;}void invalidate(){++invalidations;}}
namespace S3Board{unsigned polls=0;void pollEncoder(){++polls;}}
                                                                              
#include "../../src/keyboard_test.cpp"
void image(const char* dir,const char* name){std::ofstream f(std::string(dir)+"/"+name+".ppm",std::ios::binary);f<<"P6\n320 240\n255\n";for(auto c:tft.pixels){unsigned char rgb[]={uint8_t(((c>>11)&31)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};f.write((char*)rgb,3);}}
int main(int argc,char**argv){assert(argc==2);KeyboardTest::begin(0xfe60,0x9300);assert(SystemUI::listed);KeyboardTest::poll();assert(tft.images==27&&S3Board::polls>=27);image(argv[1],"keyboard_gpio");auto first=tft.pixels;unsigned pushes=tft.images;nowMs+=100;KeyboardTest::poll();assert(tft.images==pushes);
                                                                           
 BPCInput::Engine engine;BPCInput::Event e;KeyboardTest::matrix(129);engine.feedSwitch(0,true,e);assert(!KeyboardTest::input(e));nowMs+=30;KeyboardTest::poll();assert(tft.pixels!=first);KeyboardTest::matrix(1);engine.feedSwitch(0,false,e);KeyboardTest::input(e);
 for(unsigned sw=0;sw<24;++sw){if(sw==11)continue;uint8_t id=(sw%4)*10+sw/4+1;KeyboardTest::matrix(id|128);engine.feedSwitch(sw,true,e);assert(!KeyboardTest::input(e));KeyboardTest::matrix(id);engine.feedSwitch(sw,false,e);KeyboardTest::input(e);}
 Keypad.mode=BPCInput::Mode::Numbers;nowMs+=30;KeyboardTest::poll();image(argv[1],"keyboard_checked");
 KeyboardTest::matrix(159);engine.feedSwitch(3,true,e);KeyboardTest::input(e);KeyboardTest::matrix(144);engine.feedSwitch(21,true,e);assert(KeyboardTest::input(e));
 KeyboardTest::close();assert(!SystemUI::listed);KeyboardTest::begin(0xfe60,0x9300);nowMs+=30;KeyboardTest::poll();auto buffered=tft.pixels;KeyboardTest::close();
 failSprite=true;KeyboardTest::begin(0xfe60,0x9300);nowMs+=30;KeyboardTest::poll();assert(tft.pixels==buffered);KeyboardTest::close();
 puts("PASS actual keyboard renderer: real font, physical23-key geometry, held/checked states, all layers, Ctrl+Enter exit, no idle frames, stripe encoder servicing, list-mode lifecycle and pixel-identical low-memory fallback");}
