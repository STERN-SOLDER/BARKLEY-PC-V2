#include "sdk.h"
#include "s3_board.h"
#include "mp3_speaker.h"
#include <fstream>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "hostjpeg/stb_image.h"
#include <esp_rom_tjpgd.h>
namespace S3Board {void poll(){}void pollEncoder(){}void menuHaptic(){}void cancelMenuHaptic(){}bool diagnosticVibration(bool){return true;}bool diagnosticAmp(bool){return true;}bool diagnosticUSBHost(bool){return true;}bool setBoostAwake(bool){return true;}}
namespace MP3Speaker {Reader reader=nullptr;bool on=false,available=false,fail=false;bool begin(Reader r){reader=r;return available=!fail;}bool setPlaying(bool x){on=x&&available;return !x||on;}void stop(){on=false;available=false;}void poll(){if(SystemSettings::energySaving())on=false;}bool ready(){return available;}bool playing(){return on;}const char* error(){return "Mock audio failure";}}
namespace AppBoot {bool returned=false,fail=false;bool armShellReturn(char*,size_t){return true;}bool returnToShell(char* e,size_t n){if(fail){strlcpy(e,"Cannot select shell",n);return false;}returned=true;return true;}}
namespace SystemUI {void poll();struct Frame{~Frame(){poll();}};bool fullscreen=false;void videoFullscreen(bool b){fullscreen=b;}void begin(){}void theme(uint16_t){}void invalidate(){}void poll(){}void setRedraw(void(*)()){}bool animationActive(){return false;}}
#include "../wheel/mock_runtime.h"
                                                                                     
std::vector<uint8_t> compressed;
extern "C" esp_rom_tjpgd_result_t esp_rom_tjpgd_prepare(esp_rom_tjpgd_dec_t* d,esp_rom_tjpgd_input_function_t in,void*,uint32_t,void* dev){d->device=dev;compressed.clear();uint8_t b[512];for(;;){uint32_t n=in(d,b,sizeof(b));compressed.insert(compressed.end(),b,b+n);if(n<sizeof(b))break;}int w,h,c;if(!stbi_info_from_memory(compressed.data(),compressed.size(),&w,&h,&c))return JDR_FMT1;d->width=w;d->height=h;return JDR_OK;}
extern "C" esp_rom_tjpgd_result_t esp_rom_tjpgd_decomp(esp_rom_tjpgd_dec_t* d,esp_rom_tjpgd_output_function_t out,uint8_t){int w,h,c;uint8_t* rgb=stbi_load_from_memory(compressed.data(),compressed.size(),&w,&h,&c,3);if(!rgb)return JDR_FMT1;bool ok=true;for(int y=0;y<h;++y){esp_rom_tjpgd_rect_t r{0,uint16_t(w-1),uint16_t(y),uint16_t(y)};if(!out(d,rgb+y*w*3,&r)){ok=false;break;}}stbi_image_free(rgb);return ok?JDR_OK:JDR_INTR;}
#include "../../src/apps/video_main.cpp"
void tick(unsigned ms=10){nowMs+=ms;loop();}void press(unsigned sw){Keypad.raw.push_back(uint8_t(128+sw%4*10+sw/4+1));tick();Keypad.raw.push_back(uint8_t(sw%4*10+sw/4+1));tick();}
void pump(unsigned blocks){uint8_t pcm[1024];for(unsigned i=0;i<blocks;++i){if(MP3Speaker::playing())assert(MP3Speaker::reader(pcm,sizeof(pcm))==1024);tick(6);}}
int main(int argc,char** argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);auto data=std::make_shared<std::vector<uint8_t>>(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());SD.files["/videos/A.avi"]=data;SD.files["/videos/B.avi"]=data;setup();assert(initialized&&count==2&&page==Page::List&&!loaded);Keypad.enc.push_back(1);tick();assert(list.cursor==1);Keypad.enc.push_back(-1);tick();assert(list.cursor==0);
 for(unsigned mode=0;mode<3;++mode){press(6);assert(list.cursor==1);press(5);assert(list.cursor==0);press(7);}press(21);assert(page==Page::Playing&&playing&&loaded&&MP3Speaker::playing()&&SystemUI::fullscreen);pump(180);assert(position>800&&tft.gameImages>30);auto before=position;press(21);assert(!playing&&!MP3Speaker::playing());auto paused=position;auto images=tft.gameImages;tick(4000);assert(position==paused&&tft.gameImages==images);press(15);assert(playing);pump(40);assert(position>=paused);press(5);assert(volume==75);press(6);assert(volume==70);press(10);assert(position>=10000);press(2);assert(position<2200);Keypad.enc.push_back(1);tick();assert(position>=5000);press(0);assert(page==Page::List&&!loaded&&!MP3Speaker::playing()&&!SystemUI::fullscreen);
 press(21);assert(playing);assert(SystemSettings::setEnergySaving(true));tick();assert(!playing&&!MP3Speaker::playing());press(21);assert(!playing&&strstr(error,"Energy"));assert(SystemSettings::setEnergySaving(false));press(21);assert(playing);pump(20);assert(SystemSettings::setTheme(1));press(0);assert(color==UITheme::get(1).light);
 press(21);assert(loaded&&playing);press(5);assert(volume==75);screenOn=false;tick();assert(hidden&&!loaded&&!playing&&page==Page::List);screenOn=true;tick();assert(!hidden&&page==Page::List&&!playing&&count==2);
 press(0);assert(page==Page::Confirm&&menu.cursor==0&&!AppBoot::returned);press(21);assert(page==Page::List&&!AppBoot::returned);press(0);Keypad.enc.push_back(1);tick();assert(menu.cursor==1);press(21);assert(AppBoot::returned&&leaving&&!MP3Speaker::playing()&&prefValues["bpc-video/volume"]==75);
 heap_caps_free(jpeg);heap_caps_free(pixels);heap_caps_free(ringMemory);heap_caps_free(workspace);hud.deleteSprite();puts("PASS actual video frontend: shared bounded animated list, S/X all3 modes/encoder, real JPEG frames+PCM, pause/resume freezes time, both seek controls, volume, policy suspension, theme, list return, default-No shell confirmation and cleanup");}
