#include "shared_audio.h"
#include "app_keyboard_console.h"
#include <Arduino.h>
#include <SD.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_rom_tjpgd.h>
#include <strings.h>
#include "hardware.h"
#include "keypad.h"
#include "app_boot.h"
#include "ui_theme.h"
#include "wheel_menu.h"
#include "system_settings.h"
#include "s3_board.h"
#include "mp3_speaker.h"
#include "video/avi.h"
#include "video/audio.h"
namespace {
constexpr unsigned MAX_VIDEOS=128,RING_SIZE=131072;
char paths[MAX_VIDEOS][144]={},error[128]={};unsigned count=0;bool hidden=false,initialized=false,limited=false,loaded=false,playing=false,leaving=false;
ClassicList::State list,menu;enum class Page {List,Playing,Options,Confirm};Page page=Page::List,confirmFrom=Page::List;
TFT_eSprite hud(&tft);
uint16_t color=0xfe60;uint32_t lastFrame=0,shownFrame=UINT32_MAX,position=0,basePosition=0,started=0,audioOffset=0;
uint8_t volume=70,savedVolume=70;bool fresh=true,dirty=true,wasPlaying=false,openingCancelled=false;std::atomic<bool> audioEOF{false};
uint8_t* jpeg=nullptr;uint8_t* ringMemory=nullptr;uint16_t* pixels=nullptr;uint8_t* workspace=nullptr;
VideoAudio::Ring ring;File file;VideoAVI::Movie movie;
struct SDInput:VideoAVI::IO {uint32_t size()const override{return file.size();}bool readAt(uint32_t at,void* dst,size_t n)override{return file.seek(at)&&file.read(static_cast<uint8_t*>(dst),n)==n;}} input;
const char* basename(const char* path){const char* p=strrchr(path,'/');return p?p+1:path;}
void* allocate(size_t n){return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
void redraw(){fresh=dirty=true;shownFrame=UINT32_MAX;}
void theme(){static uint32_t revision=UINT32_MAX;const auto& settings=SystemSettings::get();color=UITheme::get(settings.theme).light;if(revision!=SystemSettings::revision()){revision=SystemSettings::revision();if(page!=Page::Playing||!playing)dirty=true;}SystemUI::theme(color);}
void label(char* dst,size_t n,const char* path){strlcpy(dst,basename(path),n);char* dot=strrchr(dst,'.');if(dot)*dot=0;}
const char* videoLabel(int i){static char title[128];label(title,sizeof(title),paths[i]);return title;}
void scan(){count=0;limited=false;if(!sdCardOK)return;File dir=SD.open("/videos");if(!dir||!dir.isDirectory())return;
 for(File f=dir.openNextFile();f;f=dir.openNextFile()){const char* name=basename(f.name());const char* dot=strrchr(name,'.');if(!f.isDirectory()&&dot&&!strcasecmp(dot,".avi")){if(count>=MAX_VIDEOS||strlen(name)+9>=sizeof(paths[0]))limited=true;else snprintf(paths[count++],sizeof(paths[0]),"/videos/%s",name);}f.close();delay(0);}dir.close();
 for(unsigned i=1;i<count;++i){char item[144];strlcpy(item,paths[i],sizeof(item));unsigned j=i;while(j&&strcasecmp(paths[j-1],item)>0){memcpy(paths[j],paths[j-1],sizeof(item));--j;}memcpy(paths[j],item,sizeof(item));}list.reset();}
uint32_t current(){if(!playing)return position;uint64_t now=uint64_t(basePosition)+(movie.audioBytes?ring.clockMs():uint32_t(millis()-started));return now<movie.durationMs()?uint32_t(now):movie.durationMs();}
void stopAudio(){MP3Speaker::setPlaying(false);MP3Speaker::stop();}
void pauseVideo(){if(!playing)return;position=current();playing=false;stopAudio();ring.reset();shownFrame=UINT32_MAX;dirty=true;}
void closeMovie(){pauseVideo();stopAudio();movie.close();file.close();loaded=false;audioEOF.store(false);position=basePosition=0;shownFrame=UINT32_MAX;}
void back(){closeMovie();SystemUI::videoFullscreen(false);SystemUI::invalidate();page=Page::List;fresh=dirty=true;}
int32_t audioRead(uint8_t* out,int32_t n){return ring.read(out,n,audioEOF.load());}
bool refill(unsigned blocks=4){uint8_t bytes[4096];for(unsigned i=0;i<blocks&&ring.freeBytes()>=sizeof(bytes)&&audioOffset<movie.audioBytes;++i){size_t n=0;if(!movie.pcm(audioOffset,bytes,sizeof(bytes),n)||!n||!ring.push(bytes,n)){strlcpy(error,"Cannot read video audio",sizeof(error));return false;}audioOffset+=n;S3Board::pollEncoder();}audioEOF.store(audioOffset>=movie.audioBytes);return true;}
bool resume(){if(!loaded)return false;if(position>=movie.durationMs())position=0;if(movie.audioBytes&&(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())){strlcpy(error,"Disable Energy saving for sound",sizeof(error));dirty=true;return false;}
 error[0]=0;stopAudio();ring.reset();ring.volume(volume);basePosition=position;audioOffset=uint32_t(uint64_t(position)*22050/1000)*2;if(audioOffset>movie.audioBytes)audioOffset=movie.audioBytes;audioEOF.store(false);
 if(movie.audioBytes){if(!refill(RING_SIZE/4096)||!MP3Speaker::begin(audioRead)||!MP3Speaker::setPlaying(true)){if(!error[0])strlcpy(error,MP3Speaker::error(),sizeof(error));stopAudio();dirty=true;return false;}}
 started=millis();playing=true;shownFrame=UINT32_MAX;dirty=true;return true;}
void seek(int seconds){bool active=playing;pauseVideo();int64_t next=int64_t(position)+int64_t(seconds)*1000;position=next<0?0:next>=movie.durationMs()?movie.durationMs()-1:uint32_t(next);shownFrame=UINT32_MAX;dirty=true;if(active)resume();}
struct Decode {const uint8_t* data;uint32_t size,at;int dx,dy;};
uint32_t jpgIn(esp_rom_tjpgd_dec_t* dec,uint8_t* dst,uint32_t n){auto& d=*static_cast<Decode*>(dec->device);if(n>d.size-d.at)n=d.size-d.at;if(dst)memcpy(dst,d.data+d.at,n);d.at+=n;return n;}
uint32_t jpgOut(esp_rom_tjpgd_dec_t* dec,void* image,esp_rom_tjpgd_rect_t* rect){auto& d=*static_cast<Decode*>(dec->device);auto* src=static_cast<uint8_t*>(image);unsigned w=rect->right-rect->left+1,h=rect->bottom-rect->top+1;
 for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){int xx=d.dx+rect->left+x,yy=d.dy+rect->top+y;unsigned at=(y*w+x)*3;if(xx<0||xx>=320||yy<0||yy>=240)return 0;pixels[yy*320+xx]=uint16_t(src[at]>>3)<<11|uint16_t(src[at+1]>>2)<<5|(src[at+2]>>3);}return 1;}
bool decode(uint32_t index){uint32_t n=0;if(!movie.frame(index,jpeg,VideoAVI::MAX_JPEG,n)){strlcpy(error,movie.problem,sizeof(error));return false;}Decode d{jpeg,n,0,int(320-movie.width)/2,int(240-movie.height)/2};esp_rom_tjpgd_dec_t dec={};
 if(esp_rom_tjpgd_prepare(&dec,jpgIn,workspace,8192,&d)!=JDR_OK||dec.width!=movie.width||dec.height!=movie.height||esp_rom_tjpgd_decomp(&dec,jpgOut,0)!=JDR_OK){strlcpy(error,"JPEG not supported; use Video converter",sizeof(error));return false;}shownFrame=index;return true;}
void drawPixels(){bool swap=tft.getSwapBytes();tft.setSwapBytes(true);for(int y=0;y<240;y+=8){tft.pushGamePixels(0,y,320,8,pixels+y*320);S3Board::pollEncoder();}tft.setSwapBytes(swap);}
void overlay(){                                                                             
 char status[72];snprintf(status,sizeof(status),"%s %02lu:%02lu / %02lu:%02lu  VOL %u%%",playing?"PLAY":"PAUSE",(unsigned long)(position/60000),(unsigned long)(position/1000%60),(unsigned long)(movie.durationMs()/60000),(unsigned long)(movie.durationMs()/1000%60),volume);
 if(!hud.getPointer()){hud.setColorDepth(16);if(!hud.createSprite(320,24))return;}hud.fillSprite(TFT_BLACK);hud.setTextColor(color,TFT_BLACK);hud.setTextSize(1);hud.setCursor(6,3);hud.print(status);hud.setCursor(6,14);hud.print(error[0]?error:"ENTER/SPACE play | Z/C seek | ESC list");hud.pushSprite(0,216);}
bool opening(uint8_t percent){S3Board::poll();for(int i=0;i<8&&Keypad.available();++i){BPCInput::Event e;if(Keypad.readInput(e)&&e.pressed()&&e.key==KEY_ESC)openingCancelled=true;}if(openingCancelled)return false;
 if(displaysReady()){char text[80];snprintf(text,sizeof(text),"Reading video index %u%%",percent);WheelMenu::draw(list,count,videoLabel,color,SystemSettings::get().menuSize,0,24,320,216,"VIDEO",text);}return true;}
void openVideo(){if(!count)return;closeMovie();error[0]=0;openingCancelled=false;file=SD.open(paths[list.cursor]);if(!file||!movie.open(input,allocate,heap_caps_free,opening)){strlcpy(error,openingCancelled?"Opening cancelled":!file?"Cannot open video on microSD":movie.problem,sizeof(error));movie.close();file.close();dirty=true;return;}
 if(!jpeg)jpeg=static_cast<uint8_t*>(allocate(VideoAVI::MAX_JPEG));if(!pixels)pixels=static_cast<uint16_t*>(allocate(320*240*2));if(!ringMemory)ringMemory=static_cast<uint8_t*>(allocate(RING_SIZE));if(!workspace)workspace=static_cast<uint8_t*>(heap_caps_malloc(8192,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
 if(!jpeg||!pixels||!ringMemory||!workspace){strlcpy(error,"Not enough RAM for video",sizeof(error));movie.close();file.close();dirty=true;return;}ring.attach(ringMemory,RING_SIZE);memset(pixels,0,320*240*2);loaded=true;position=0;page=Page::Playing;SystemUI::videoFullscreen(true);tft.fillScreen(TFT_BLACK);if(!decode(0)){back();return;}drawPixels();if(!resume())dirty=true;}
void exitApp(){char why[128];closeMovie();if(volume!=savedVolume){Preferences p;if(p.begin("bpc-video",false)){if(p.putUChar("volume",volume))savedVolume=volume;p.end();}}if(AppBoot::returnToShell(why,sizeof(why))){leaving=true;return;}strlcpy(error,why,sizeof(error));SystemUI::videoFullscreen(false);page=Page::List;fresh=dirty=true;}
void confirm(){confirmFrom=page;wasPlaying=playing;pauseVideo();SystemUI::videoFullscreen(false);page=Page::Confirm;menu.reset(0);fresh=dirty=true;}
void options(){wasPlaying=playing;pauseVideo();SystemUI::videoFullscreen(false);page=Page::Options;menu.reset(0);fresh=dirty=true;}
void key(const BPCInput::Event& e){if(!e.pressed())return;KeyCode k=BPCInput::listKey(e);
 if(page==Page::List){if(k==KEY_UP||k==KEY_DOWN){list.step(k==KEY_UP?-1:1,count);dirty=true;}else if(k==KEY_ENTER||k==KEY_SPACE)openVideo();else if(k==KEY_ESC||k==KEY_MENU)confirm();return;}
 if(page==Page::Playing){if(e.key==KEY_ESC){back();return;}if(e.key==KEY_MENU){options();return;}if(e.source==BPCInput::Source::Encoder){seek(e.delta*5);return;}if(e.sw==21||e.sw==15){if(playing)pauseVideo();else resume();return;}if(e.sw==2||e.sw==10){seek(e.sw==2?-10:10);return;}if(e.sw==5||e.sw==6){volume=e.sw==5?(volume>=95?100:volume+5):(volume<5?0:volume-5);ring.volume(volume);if(!playing)dirty=true;}return;}
 if(k==KEY_UP||k==KEY_DOWN){menu.step(k==KEY_UP?-1:1,page==Page::Confirm?2:3);dirty=true;return;}
 if(page==Page::Confirm){if(k==KEY_ESC||(k==KEY_ENTER&&menu.cursor==0)){page=confirmFrom;fresh=dirty=true;if(page==Page::Playing){SystemUI::videoFullscreen(true);shownFrame=UINT32_MAX;if(wasPlaying)resume();}}else if(k==KEY_ENTER)exitApp();return;}
 if(k==KEY_ESC||(k==KEY_ENTER&&menu.cursor==0)){page=Page::Playing;SystemUI::videoFullscreen(true);shownFrame=UINT32_MAX;resume();dirty=true;}else if(k==KEY_ENTER&&menu.cursor==1)back();else if(k==KEY_ENTER)confirm();}
void drawMenu(){if(fresh){tft.fillRect(0,0,320,240,TFT_BLACK);SystemUI::invalidate();fresh=false;}auto& s=page==Page::List?list:menu;
 if(page==Page::List){const char* detail=count?"ENTER play / ESC exit":"Copy AVI videos to /videos";WheelMenu::draw(s,count,videoLabel,color,SystemSettings::get().menuSize,0,24,320,216,"VIDEOS",detail,error[0]?error:limited?"Showing first128 videos":"");}
 else if(page==Page::Confirm)WheelMenu::draw(s,2,[](int i){return i?"Yes":"No";},color,SystemSettings::get().menuSize,0,24,320,216,"EXIT TO STERN OS?");
 else WheelMenu::draw(s,3,[](int i){return i==0?"Resume":i==1?"Video list":"Exit to shell";},color,SystemSettings::get().menuSize,0,24,320,216,"VIDEO / PAUSED");dirty=false;}
}
void setup(){
Serial.begin(115200);char why[128];if(!AppBoot::armShellReturn(why,sizeof(why))){Serial.println(why);return;}SystemSettings::useApplicationSettings("bpc-video");
    initDisplays();Keypad.begin();Keypad.setInputContext(BPCInput::Context::Default);SystemUI::setRedraw(redraw);theme();mountSD();scan();initialized=true;Preferences p;if(p.begin("bpc-video",true)){volume=p.getUChar("volume",70);if(volume>100)volume=70;savedVolume=volume;p.end();}volume=SharedAudio::volume(volume);drawMenu();}
void loop(){AppKeyboardConsole::poll();if(!initialized){delay(20);return;}SystemUI::Frame systemFrame;if(leaving){delay(10);return;}theme();S3Board::poll();MP3Speaker::poll();
 if(!displaysReady()){if(!hidden){const bool hadMovie=loaded;back();if(hadMovie)strlcpy(error,"Display off; playback stopped",sizeof(error));hidden=true;}delay(3);return;}
 if(hidden){initDisplays();if(!displaysReady()){delay(3);return;}mountSD();scan();hidden=false;fresh=dirty=true;SystemUI::videoFullscreen(false);}
 for(int i=0;i<16&&Keypad.available();++i){BPCInput::Event e;if(Keypad.readInput(e))key(e);}
 if(page==Page::Playing&&loaded){if(playing){if(movie.audioBytes&&(!MP3Speaker::playing()||ring.underrun())){pauseVideo();strlcpy(error,"Audio paused; ENTER to resume",sizeof(error));}else if(movie.audioBytes&&!refill()){pauseVideo();}position=current();if(position>=movie.durationMs())pauseVideo();}
  uint32_t frame=movie.frameAt(position);if(shownFrame!=frame||dirty){if(!decode(frame)){back();}else{drawPixels();if(!playing)overlay();dirty=false;}}
 }else if(uint32_t(millis()-lastFrame)>=WheelMenu::FRAME_MS){auto& state=page==Page::List?list:menu;if(dirty||fresh||state.moving()){state.animate();drawMenu();lastFrame=millis();}}
 delay(1);}
