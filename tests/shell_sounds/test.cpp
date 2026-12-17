#include "driver/i2s.h"
#include "freertos/task.h"
#include "shell_sounds.h"
#include "shared_audio.h"
#include "shell_sound_data.h"
#include "encoder_click_data.h"
namespace SystemSettings {bool saving=false;bool energySaving(){return saving;}}
namespace S3Board {bool amp=false,lid=true;bool ready(){return true;}bool physicalDisplaySupplyEnabled(){return lid;}bool diagnosticAmp(bool on){amp=on;return true;}const char* outputError(){return "mock";}}
void step(){assert(workerFn&&taskAlive);runningWorker=true;try{workerFn(nullptr);}catch(TickEnd&){}runningWorker=false;nowMs+=1;ShellSounds::poll();}
int main(){
 using namespace ShellSounds;
 assert(SharedAudio::volume(70)==70);assert(SharedAudio::setVolume(25));assert(SharedAudio::volume(70)==25);assert(!SharedAudio::setVolume(101)&&SharedAudio::volume()==25);
 assert(config().enabled&&config().volume==35);assert(configure({1,50}));
 prefFail=true;assert(!configure({0,0})&&config().enabled&&config().volume==50);prefFail=false;
 for(unsigned id=2;id<=4;++id){
  transmitted.clear();play(Effect(id));poll();assert(installed&&started&&S3Board::amp);
  for(unsigned n=0;n<20000&&taskAlive;++n)step();assert(!installed&&!taskAlive&&!S3Board::amp);
  const auto& clip=ShellSoundData::clips[id];assert(transmitted.size()>=clip.samples*16);
  for(unsigned i=0;i<clip.samples*4;++i){int16_t left,right;memcpy(&left,transmitted.data()+i*4,2);memcpy(&right,transmitted.data()+i*4+2,2);assert(left==right&&left==int32_t(clip.pcm[i/4])*256*50/100);}
 }

                                                                          
 static_assert(sizeof(EncoderClickData::pcm)==144);
 std::vector<uint8_t> clickBytes;
 for (const int8_t pcm : EncoderClickData::pcm) {
  const uint16_t sample = uint16_t(int32_t(pcm)*256*28/100);
  for (int channel=0;channel<8;++channel) {
   clickBytes.push_back(uint8_t(sample));
   clickBytes.push_back(uint8_t(sample >> 8));
  }
 }
 auto clickCount = [&] {
  unsigned count = 0;
  auto position = transmitted.begin();
  while ((position=std::search(position,transmitted.end(),clickBytes.begin(),clickBytes.end()))!=transmitted.end()) {
   ++count;
   position+=clickBytes.size();
  }
  return count;
 };
 const unsigned beforeScroll = uninstalls;
 transmitted.clear();
 for (int detent=0;detent<100;++detent) {
  play(Effect::Encoder);poll();
  for (int ms=0;ms<130;++ms) step();
  assert(uninstalls==beforeScroll && S3Board::amp);
 }
 for (int ms=0;ms<500&&taskAlive;++ms) step();
 assert(!taskAlive && uninstalls==beforeScroll+1 && !S3Board::amp && !installed);
 assert(clickCount()==100);

                                                                
 transmitted.clear();
 play(Effect::Encoder);poll();step();
 for (int detent=0;detent<1000;++detent) {play(Effect::Encoder);poll();}
 for (int ms=0;ms<75;++ms) step();
 const auto outputAfterClick = transmitted.size();
 assert(clickCount()==2 && outputAfterClick==6144);
 for (int ms=0;ms<25;++ms) step();
 assert(transmitted.size()==outputAfterClick);
 for (int ms=0;ms<500&&taskAlive;++ms) step();
 assert(!taskAlive);

                                                                          
 play(Effect::Encoder);setEncoderEnabled(false);poll();assert(!taskAlive && !encoderEnabled());
 play(Effect::Encoder);poll();assert(!taskAlive);
 play(Effect::Enter);poll();assert(taskAlive);stop();
 setEncoderEnabled(true);

                                                                               
 installFail=true;play(Effect::Encoder);poll();assert(!taskAlive);
 installFail=false;
 play(Effect::Encoder);poll();assert(!taskAlive);
 nowMs+=250;
 play(Effect::Encoder);poll();assert(taskAlive);stop();

 play(Effect::Success);poll();for(int i=0;i<100;++i){play(Effect::Encoder);step();}stop();assert(!taskAlive&&!installed);
 assert(configure({0,50}));play(Effect::Cancel);poll();assert(!taskAlive);
 assert(configure({1,50}));SystemSettings::saving=true;play(Effect::Success);poll();assert(!taskAlive);SystemSettings::saving=false;
 nowMs+=120;play(Effect::Encoder);poll();SystemSettings::saving=true;poll();assert(!taskAlive&&!S3Board::amp);SystemSettings::saving=false;
 S3Board::lid=false;play(Effect::Enter);poll();assert(!taskAlive);S3Board::lid=true;
 assert(configure({1,0}));play(Effect::Success);poll();assert(!taskAlive);
 puts("PASS actual shell sounds + I2S backend: 4 compact 8-bit clips, stereo/resampling/gain, drain before OFF, 100 spaced detents in one I2S session, one pending click at full audio rate, idle DMA, independent encoder mute, failure cooldown/recovery, immediate disable/mute/energy/lid cleanup, atomic settings failure, stable optional media-volume key");
}
