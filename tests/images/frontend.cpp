#include "sdk.h"
#include "system_settings.h"
#include "s3_board.h"
#include "image_decode.h"
namespace ClockService {void begin(){}}
namespace S3Board {
unsigned pulses=0;
void menuHaptic(){if(SystemSettings::hapticsEnabled())++pulses;}
void cancelMenuHaptic(){}bool diagnosticVibration(bool){return true;}bool diagnosticAmp(bool){return true;}bool diagnosticUSBHost(bool){return true;}bool setBoostAwake(bool){return true;}
}
namespace AppBoot {
bool returned=false,fail=false;
bool armShellReturn(char*,size_t){return true;}
bool returnToShell(char* e,size_t n){if(fail){strlcpy(e,"Return failed",n);return false;}returned=true;return true;}
}
namespace SystemUI {
bool fullscreen=false;unsigned polls=0;
void imageFullscreen(bool on){fullscreen=on;}void listMode(bool){}
void poll(){++polls;}void begin(){}void theme(uint16_t){}void invalidate(){}
void setRedraw(void(*)()){}bool animationActive(){return false;}
}
#include "../wheel/mock_runtime.h"
#include "../../src/apps/image_viewer_main.cpp"
void tick(unsigned ms=35){nowMs+=ms;loop();}
void press(unsigned sw){Keypad.raw.push_back(uint8_t(128+sw%4*10+sw/4+1));tick();Keypad.raw.push_back(uint8_t(sw%4*10+sw/4+1));tick();}
std::shared_ptr<std::vector<uint8_t>> photo(uint16_t colour){
 auto data=std::make_shared<std::vector<uint8_t>>(320*240*2);
 for(int y=0;y<240;++y)for(int x=0;x<320;++x){
                                                                         
  uint16_t p=y<30||y>=210?0:uint16_t(colour^(x+y*320));
  (*data)[(y*320+x)*2]=uint8_t(p);(*data)[(y*320+x)*2+1]=uint8_t(p>>8);
 }
 return data;
}
void checkPixels(const std::vector<uint8_t>& data){
 for(size_t i=0;i<320*240;++i)assert(tft.screen[i]==uint16_t(data[2*i]|uint16_t(data[2*i+1])<<8));
}
int main(){
 const auto first=photo(0x1234),second=photo(0x5678),third=photo(0x9abc);
 SD.folders.insert("/images");SD.files["/images/1.raw"]=first;SD.files["/images/2.raw"]=second;SD.files["/images/3.raw"]=third;
 assert(SystemSettings::setHapticsEnabled(true));setup();assert(returnReady&&imageCount==3&&!viewing&&!SystemUI::fullscreen);
 Keypad.enc.push_back(1);tick();assert(selected==1&&S3Board::pulses==1);
 Keypad.enc.push_back(-1);tick();assert(selected==0&&S3Board::pulses==2);
 press(21);assert(viewing&&SystemUI::fullscreen);checkPixels(*first);
 auto frames=WheelMenu::frames;auto images=tft.images;for(int i=0;i<5;++i)tick();assert(WheelMenu::frames==frames&&tft.images==images);
 for(int i=0;i<7;++i){auto pulses=S3Board::pulses;Keypad.enc.push_back(1);tick();assert(selected==(i+1)%3&&S3Board::pulses==pulses+1&&SystemUI::fullscreen);checkPixels(*SD.files[paths[selected]]);}
 selected=0;showImage();Keypad.enc.push_back(-1);tick();assert(selected==2);checkPixels(*third);
                                                                             
 onKey(KEY_C);assert(selected==0);checkPixels(*first);onKey(KEY_Z);assert(selected==2);
 assert(SystemSettings::setHapticsEnabled(false));auto pulses=S3Board::pulses;
 Keypad.enc.push_back(1);tick();assert(selected==0&&S3Board::pulses==pulses);
 assert(SystemSettings::setHapticsEnabled(true));Keypad.enc.push_back(-1);tick();assert(selected==2&&S3Board::pulses==pulses+1);
 SD.files[paths[selected]]=std::make_shared<std::vector<uint8_t>>(4);showImage();assert(!SystemUI::fullscreen&&imageError[0]);
 Keypad.enc.push_back(1);tick();assert(selected==0&&SystemUI::fullscreen);checkPixels(*first);
 screenOn=false;tick();screenOn=true;tick();assert(viewing&&SystemUI::fullscreen);checkPixels(*first);
 press(0);assert(!viewing&&!SystemUI::fullscreen&&!AppBoot::returned);
 imageCount=1;selected=0;showImage();Keypad.enc.push_back(1);tick();assert(selected==0);Keypad.enc.push_back(-1);tick();assert(selected==0);
 imageCount=0;moveImage(1);moveImage(-1);assert(selected==0);
 imageCount=1;showList();press(0);assert(AppBoot::returned);
 puts("PASS actual Images frontend+RAW decoder: all76800 pixels exact, black borders/aspect unchanged, no header/list frames while viewing, encoder one step/one shared haptic, forward/backward wrap incl.Z/C, global OFF/ON,0/1 images, error/lid/list/shell transitions");
}
