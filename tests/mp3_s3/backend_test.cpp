#include "driver/i2s.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "mp3_speaker.h"
namespace SystemSettings {bool saving=false;bool five=true;bool peripheral5VEnabled(){return five;}bool energySaving(){return saving;}}
namespace S3Board {bool amp=false,ampFail=false;bool ready(){return true;}bool diagnosticAmp(bool on){if(on&&ampFail)return false;amp=on;return true;}const char* outputError(){return "MCP mock command failed";}}
unsigned reads=0,nextFrame=0;
int32_t readPCM(uint8_t* out,int32_t n){++reads;for(int i=0;i<n;i+=4){uint32_t v=nextFrame++;memcpy(out+i,&v,4);}return n;}
void step(){assert(taskAlive&&workerFn);runningWorker=true;try{workerFn(nullptr);assert(false);}catch(TickEnd&){}runningWorker=false;}
int main(){
 assert(MP3Speaker::begin(readPCM)&&!S3Board::amp&&!started&&!MP3Speaker::playing());
 step();assert(reads==0);assert(MP3Speaker::setPlaying(true)&&S3Board::amp&&started);
 for(int i=0;i<8;++i)step();assert(reads==1&&transmitted.size()==1024);
 for(unsigned i=0;i<256;++i){uint32_t v;memcpy(&v,transmitted.data()+i*4,4);assert(v==i);}
 step();assert(reads==2);assert(MP3Speaker::setPlaying(false)&&!S3Board::amp&&!started);auto bytes=transmitted.size();step();assert(transmitted.size()==bytes&&reads==2);
 assert(MP3Speaker::setPlaying(true));step();uint32_t v;memcpy(&v,transmitted.data()+bytes,4);assert(v==512);                                          
                                                                              
 SystemSettings::saving=true;MP3Speaker::poll();assert(!MP3Speaker::playing()&&!S3Board::amp&&!started&&MP3Speaker::ready());
 assert(!MP3Speaker::setPlaying(true)&&MP3Speaker::ready()&&!MP3Speaker::error()[0]);bytes=transmitted.size();step();assert(transmitted.size()==bytes);
 SystemSettings::saving=false;MP3Speaker::poll();assert(!MP3Speaker::playing());assert(MP3Speaker::setPlaying(true)&&S3Board::amp);step();
 writeFail=true;step();assert(!MP3Speaker::playing());MP3Speaker::poll();assert(!S3Board::amp&&!MP3Speaker::ready()&&MP3Speaker::error()[0]);MP3Speaker::stop();writeFail=false;assert(!installed&&!taskAlive);
 for(int failure=0;failure<5;++failure){
  installFail=failure==0;pinsFail=failure==1;taskFail=failure==2;semaphoreFail=failure==3;S3Board::ampFail=failure==4;
  bool ok=MP3Speaker::begin(readPCM);if(failure==4){assert(ok);assert(!MP3Speaker::setPlaying(true));}else assert(!ok);
  MP3Speaker::stop();assert(!installed&&!taskAlive&&!S3Board::amp);
 }
 installFail=pinsFail=taskFail=semaphoreFail=S3Board::ampFail=false;
                                                                          
                                                                            
 nextFrame=0;transmitted.clear();assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));
 for(unsigned i=0;i<30000;++i){nowMs+=10;writeTimeout=i%97==0;writeStall=i%113==0;step();MP3Speaker::poll();assert(MP3Speaker::ready()&&MP3Speaker::playing());}
 writeTimeout=writeStall=false;
 for(size_t i=0;i<transmitted.size()/4;++i){uint32_t frame;memcpy(&frame,transmitted.data()+4*i,4);assert(frame==i);}
                                                                               
 writeStall=true;for(int i=0;i<101;++i){nowMs+=20;step();MP3Speaker::poll();}
 assert(!MP3Speaker::ready()&&!MP3Speaker::playing()&&!S3Board::amp);MP3Speaker::stop();writeStall=false;
 assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));step();
 nowMs+=2100;MP3Speaker::poll();assert(!MP3Speaker::ready()&&!MP3Speaker::playing());MP3Speaker::stop();
 assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));step();MP3Speaker::stop();
 assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));S3Board::ampFail=true;
 for(int i=0;i<2;++i){nowMs+=1100;step();MP3Speaker::poll();assert(MP3Speaker::ready()&&MP3Speaker::playing());}
 S3Board::ampFail=false;nowMs+=1100;step();MP3Speaker::poll();assert(MP3Speaker::ready());
 S3Board::ampFail=true;for(int i=0;i<3;++i){nowMs+=1100;step();MP3Speaker::poll();}
 assert(!MP3Speaker::ready()&&!MP3Speaker::playing()&&!S3Board::amp);MP3Speaker::stop();S3Board::ampFail=false;
 assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));step();MP3Speaker::stop();
 assert(MP3Speaker::begin(readPCM));startFail=true;assert(!MP3Speaker::setPlaying(true));MP3Speaker::stop();assert(!S3Board::amp&&!installed&&!taskAlive);
 startFail=false;
 const unsigned beforeRapidStops = workerSelfDeletes;
 for(int i=0;i<300;++i){
  assert(MP3Speaker::begin(readPCM)&&MP3Speaker::setPlaying(true));
  step();                                                 
  MP3Speaker::stop();
  assert(!taskAlive&&!installed&&!S3Board::amp);
 }
 assert(workerSelfDeletes==beforeRapidStops+300);
 puts("PASS actual speaker backend: five simulated minutes of ordered PCM with recurring partial/zero writes and timeouts, sustained DMA/worker stall detection, I2S pins/rate, pause flush/resume, DMA errors/startup failures, energy suspension and amp/task/driver cleanup");
}
