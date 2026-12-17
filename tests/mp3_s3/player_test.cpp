#include "sdk.h"
#include "s3_board.h"
#include "mp3_speaker.h"
#include "status_led.h"
#include "system_settings.h"
#include <fstream>
namespace ClockService{void begin(){}}
namespace S3Board {MCPState m;bool inspectMCP(MCPState& o){o=m;return true;}bool readFPC(uint8_t& bits){bits=(m.pinsB&15)|8;return true;}void pollEncoder(){}void poll(){}
 void setScreenEnabled(bool enabled){screenOn=enabled;}bool screenOffByButton(){return !screenOn;}
 bool diagnosticAmp(bool){return true;}bool diagnosticUSBHost(bool){return true;}bool setBoostAwake(bool){return true;}
 unsigned pulses=0;void menuHaptic(){if(SystemSettings::hapticsEnabled())++pulses;}void cancelMenuHaptic(){}bool diagnosticVibration(bool){return true;}}
namespace MP3Speaker {bool available=true,on=false,failBegin=false,failStart=false,faulted=false;unsigned begins=0;
bool begin(Reader){++begins;faulted=failBegin;return available=!failBegin;}bool setPlaying(bool x){if(x&&failStart){faulted=true;on=available=false;return false;}on=x&&available;if(on)faulted=false;return available;}void poll(){}void stop(){on=false;available=false;}bool ready(){return available;}bool playing(){return on;}const char* error(){return faulted?"Amplifier command readback failed":"";}}
namespace AppBoot {inline bool returned=false;bool armShellReturn(char*,size_t){return true;}bool returnToShell(char*,size_t){returned=true;return true;}}
namespace StatusLED {Frame observed;bool released=false;unsigned frames=0,releases=0;bool applicationFrame(const Frame& f){++frames;released=false;observed=f;for(auto c:{f.first,f.second})assert(c.r<=38&&c.g<=38&&c.b<=38);return true;}void endTest(){released=true;++releases;}}
namespace SystemUI {void transferMode(bool){}unsigned frames=0;void begin(){}void theme(uint16_t){}void invalidate(){}void poll(){++frames;}void setRedraw(void (*)()){}bool animationActive(){return false;}}
#include "../wheel/mock_runtime.h"
#include "../../src/apps/mp3_speaker_main.cpp"
void tick(unsigned n=10){nowMs+=n;loop();}
void press(unsigned sw){Keypad.raw.push_back(uint8_t(0x80+sw%4*10+sw/4+1));tick();Keypad.raw.push_back(uint8_t(sw%4*10+sw/4+1));tick();}
void button(unsigned i){S3Board::m.pinsB&=uint8_t(~(1u<<i));tick();tick(35);S3Board::m.pinsB|=1u<<i;tick();tick(35);}
int main(int argc,char** argv){
 assert(argc>1);std::ifstream in(argv[1],std::ios::binary);auto data=std::make_shared<std::vector<uint8_t>>(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());assert(data->size()>1000);
 SD.files["/music/A.mp3"]=data;SD.files["/music/B.mp3"]=data;SD.files["/music/C.mp3"]=data;S3Board::m.pinsB=0xcf;
 if(argc>2&&std::string(argv[2])=="audio-failure"){
  MP3Speaker::failBegin=true;setup();assert(ready&&trackCount==3);
  press(21);for(int i=0;i<10;++i)tick();assert(playIntent&&!MP3Speaker::playing());
  MP3Speaker::failBegin=false;for(int i=0;i<80&&!MP3Speaker::playing();++i)tick(25);
  assert(ready&&playIntent&&current==0&&MP3Speaker::playing());
  onKey(KEY_ESC);delete engine;ring->~Ring();heap_caps_free(ring);
  puts("PASS Music startup failure: browsing remains available, requested track starts automatically after audio power/driver recovery");return 0;
 }
 if(argc>2){
  assert(SystemSettings::setEnergySaving(true));setup();tick();
  assert(ready&&trackCount==3&&MP3Speaker::ready()&&!MP3Speaker::playing()&&!musicLease&&StatusLED::frames==0);
  press(21);assert(!playIntent&&current==-1&&strstr(notice,"Energy saving"));button(2);assert(!playIntent);
  openSettings();assert(settingsOpen);closeSettings();assert(SystemSettings::setEnergySaving(false));tick();assert(!playIntent);
  press(21);for(int n=0;n<50&&priming;++n)tick();assert(playIntent&&MP3Speaker::playing());
  onKey(KEY_ESC);assert(AppBoot::returned);delete engine;ring->~Ring();heap_caps_free(ring);
  puts("PASS player cold boot in saved Energy Saving: browse/settings work, no blank LED lease or audio start, explicit playback recovers after shared policy OFF");return 0;
 }
 setup();assert(ready&&trackCount==3&&selected==0&&current==-1&&volume==100);tick();
 Keypad.enc.push_back(1);tick();assert(selected==1&&current==-1);Keypad.enc.push_back(-1);tick();assert(selected==0);
 press(21);assert(current==0&&playIntent);for(int i=0;i<50&&priming;++i)tick();assert(!priming&&MP3Speaker::playing());
                                                                                           
 {const auto* decoder=engine;const int track=current;S3Board::setScreenEnabled(false);tick(300);
  assert(playIntent&&MP3Speaker::playing()&&engine==decoder&&current==track);
  button(2);assert(!playIntent);button(2);assert(playIntent);
  button(1);assert(oledList);Keypad.enc.push_back(1);tick();const int chosen=selected;
  button(2);assert(!oledList&&current==chosen&&playIntent);
  Keypad.enc.push_back(-1);tick();assert(volume==95);Keypad.enc.push_back(1);tick();assert(volume==100);
  S3Board::setScreenEnabled(true);tick();assert(engine==decoder&&playIntent&&MP3Speaker::playing());
  openTrack(track,true);for(int i=0;i<50&&priming;++i)tick();
 }
 alignas(4) uint8_t pcm[1024];bool nonzero=false;
 for(int i=0;i<40;++i){audioPump();audioRead(pcm,sizeof(pcm));for(unsigned n=0;n<sizeof(pcm);n+=4){int16_t a,b;memcpy(&a,pcm+n,2);memcpy(&b,pcm+n+2,2);assert(a==b);nonzero|=a!=0;}tick();}
 assert(nonzero&&position()>0);ledTick();
                                                                                 
 {const int track=current;const uint64_t at=position();const auto* decoder=engine;
  MP3Speaker::failStart=true;pausePlayback();resumePlayback();tick();
  assert(ready&&playIntent&&!MP3Speaker::playing()&&current==track&&position()==at);
  const unsigned attempts=MP3Speaker::begins;for(int i=0;i<10;++i)tick();assert(MP3Speaker::begins==attempts);
  MP3Speaker::failStart=false;for(int i=0;i<80&&!MP3Speaker::playing();++i)tick(25);
  assert(playIntent&&MP3Speaker::playing()&&current==track&&engine==decoder&&position()==at);
  MP3Speaker::available=MP3Speaker::on=false;MP3Speaker::faulted=true;tick();
  assert(playIntent&&MP3Speaker::playing()&&current==track&&engine==decoder);}
 button(0);assert(current==2);button(3);assert(current==2);nextTrack(1);assert(current==0);
 button(2);assert(!playIntent&&!MP3Speaker::playing());button(2);assert(playIntent);
 button(1);assert(oledList);tick(300);assert(display.printed.find("TRACKS")!=std::string::npos&&display.printed.find("A.mp3")!=std::string::npos);
 Keypad.enc.push_back(1);tick();tick(300);assert(selected==1&&display.printed.find("B.mp3")!=std::string::npos);
 press(21);assert(current==1&&!oledList);press(9);assert(volume==95);press(13);assert(volume==100);
                                                                                         
 press(10);assert(current==2);press(2);assert(current==1);
 press(1);assert(nowPlaying);int choice=selected;
 Keypad.enc.push_back(-1);tick();assert(nowPlaying&&selected==choice&&volume==95);
 Keypad.enc.push_back(1);tick();assert(nowPlaying&&volume==100);tick(1200);
 button(1);assert(oledList);Keypad.enc.push_back(1);tick();assert(nowPlaying&&selected!=choice&&volume==100);button(1);assert(!oledList);
 onKey(KEY_G);assert(settingsOpen);onKey(KEY_ENTER);assert(!musicLED);tick(45);assert(!musicLease);unsigned idleFrames=StatusLED::frames;tick(50);assert(StatusLED::frames==idleFrames);
 onKey(KEY_X);onKey(KEY_ENTER);assert(brightnessEditing);Keypad.enc.push_back(-1);tick();assert(ledBrightness==14);onKey(KEY_ENTER);
 onKey(KEY_X);onKey(KEY_ENTER);assert(!SystemSettings::hapticsEnabled());unsigned before=S3Board::pulses;
 onKey(KEY_ESC);assert(!settingsOpen&&nowPlaying);press(0);assert(!nowPlaying&&!AppBoot::returned);
 Keypad.enc.push_back(1);tick();assert(S3Board::pulses==before);assert(SystemSettings::setHapticsEnabled(true));
 onKey(KEY_G);settingsMotion.reset(0);onKey(KEY_ENTER);assert(musicLED);ledBrightness=15;settingsChanged();onKey(KEY_ESC);assert(prefValues["bpc-mp3-s3/led_on"]==1);
                                                                                        
 int oldTrack=current;auto oldTime=position();assert(SystemSettings::setTheme(1));tick();
 assert(bright==UITheme::get(1).light&&muted==UITheme::get(1).dim&&canvas.palette[1]==bright&&listCanvas.palette[2]==muted);
 assert(current==oldTrack&&position()>=oldTime&&playIntent);
 assert(SystemSettings::setMenuSize(2));tick();motion.reset(current);listCanvas.textSizes.clear();drawClassic(false);
 assert(WheelMenu::lastFrame.size==1&&WheelMenu::lastFrame.color==bright);                                               
 assert(SystemSettings::setMenuSize(1));tick();listCanvas.textSizes.clear();drawClassic(false);
 assert(WheelMenu::lastFrame.size==1&&WheelMenu::lastFrame.color==bright);
 unsigned writesBefore=nvsWrites;for(int n=0;n<10;++n)syncSystemSettings();assert(nvsWrites==writesBefore);
                                                                                
 nowPlaying=true;volumeOverlay=true;volumeReleased=millis();assert(SystemSettings::setTheme(3));tick(60);assert(!fresh&&bright==UITheme::get(3).light);
 volumeOverlay=false;nowPlaying=false;
                                                                               
 motion.reset(0);assert(SystemSettings::setEncoderReversed(true));unsigned pulses=S3Board::pulses;Keypad.enc.push_back(1);tick();assert(selected==trackCount+1&&S3Board::pulses==pulses+1);
 assert(SystemSettings::setEncoderReversed(false));motion.reset(current);
                                                                                      
 musicLED=true;ledBrightness=15;tick(50);assert(musicLease);
 seekKey=KEY_C;seeking=true;seekWasPlaying=true;
 assert(SystemSettings::setEnergySaving(true));tick(50);
 assert(!playIntent&&!priming&&!seeking&&seekKey==KEY_NONE&&!MP3Speaker::playing()&&!musicLease&&MP3Speaker::ready());
 assert(strstr(notice,"Energy saving"));int suspendedTrack=current;
 button(2);assert(!playIntent&&current==suspendedTrack);                             
 onKey(KEY_ENTER);assert(!playIntent);                                
 assert(SystemSettings::hapticsPreferred());pulses=S3Board::pulses;Keypad.enc.push_back(1);tick();assert(S3Board::pulses==pulses);
 openSettings();settingsMotion.reset(2);onKey(KEY_ENTER);assert(!SystemSettings::hapticsPreferred());onKey(KEY_ENTER);assert(SystemSettings::hapticsPreferred()&&!SystemSettings::hapticsEnabled());closeSettings();
 assert(SystemSettings::setEnergySaving(false));tick();assert(!playIntent&&!strstr(notice,"Energy saving"));button(2);assert(playIntent);tick(50);assert(MP3Speaker::playing()&&musicLease);
                                                                                              
 ledBrightness=0;tick(50);assert(!musicLease&&StatusLED::released);ledBrightness=15;tick(50);assert(musicLease);
 pausePlayback();tick(50);assert(!musicLease);resumePlayback();tick(50);assert(musicLease);
 assert(current==oldTrack&&engine&&!engine->error()[0]);
 selected=current;motion.reset(selected);
                                                                                        
 {const int track=current;assert(SystemSettings::setPeripheral5VEnabled(false));tick();
  assert(!playIntent&&!MP3Speaker::playing()&&current==track&&strstr(notice,"5V peripherals OFF"));
  button(2);assert(!playIntent);assert(SystemSettings::setPeripheral5VEnabled(true));tick();assert(!playIntent);
  button(2);assert(playIntent);for(int n=0;n<50&&priming;++n)tick();}
                                                                        
 alignas(4) uint8_t tenMs[441*4];
 for(int n=0;n<600&&current==1;++n){audioRead(tenMs,sizeof(tenMs));tick(10);}
 assert(current==2&&playIntent&&!engine->error()[0]);
 for(int n=0;n<600&&playIntent;++n){audioRead(tenMs,sizeof(tenMs));tick(10);}
 assert(finished&&!playIntent&&!MP3Speaker::playing());
 SD.mounted=false;onKey(KEY_R);assert(trackCount==0&&strstr(notice,"No SD"));
 SD.mounted=true;onKey(KEY_R);assert(trackCount==3);press(21);
 screenOn=false;tick();assert(playIntent);screenOn=true;tick();
 for(auto theme:UITheme::themes){bright=theme.light;muted=theme.dim;fresh=dirty=true;paint();nowPlaying=true;fresh=dirty=true;paintNowPlaying();nowPlaying=false;}
                                                                                           
 MP3Loudness::Limiter limiter;assert(limiter.process(1000,1000,100,true)==2000);assert(limiter.process(1000,1000,100,false)==1000);
 for(int i=-32768;i<=32767;i+=31){int out=limiter.process(int16_t(i),int16_t(i),100,true);assert(out<=32760&&out>=-32760);}
 assert(limiter.process(32767,32767,0,true)==0);
                                                                                
 for(unsigned t=0;t<10000;t+=17){auto f=musicLight.sample(32768,true,t);StatusLED::applicationFrame(f);}
 auto f=musicLight.sample(32768,false,10001);assert(!f.first.r&&!f.first.g&&!f.first.b&&!f.second.r&&!f.second.g&&!f.second.b);
 spriteFail=true;canvasReady=false;fresh=dirty=true;paint();nowPlaying=true;paintNowPlaying();nowPlaying=false;
 press(0);assert(AppBoot::returned&&StatusLED::released&&!MP3Speaker::playing());
 delete engine;engine=nullptr;ring->~Ring();heap_caps_free(ring);ring=nullptr;
 puts("PASS actual MP3 player: real MP3 decode/mono PCM, encoder/SW21, keyboard/FPC1-4, OLED list and selection, volume, shared themes/inversion/energy with private app menu size, central haptics, LED lease release, palette/fallback,15% LEDs, Esc cleanup");
}
