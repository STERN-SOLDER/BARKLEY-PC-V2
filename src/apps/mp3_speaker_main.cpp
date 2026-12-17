#include "shared_audio.h"
#include "app_keyboard_console.h"
#include "clock_service.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_timer.h>
#include "s3_board.h"
#include "status_led.h"
#include "diagnostic_signals.h"
#include "display_transfer.h"
#include "mp3_music_led.h"
#include <freertos/FreeRTOS.h>
#include "hardware.h"
#include "keypad.h"
#include "app_boot.h"
#include "ui_theme.h"
#include "ui_motion.h"
#include "oled_marquee.h"
#include "mp3_engine.h"
#include "mp3_spectrum.h"
#include "mp3_speaker.h"
#include "audio_retry.h"
#include "classic_list.h"
#include "wheel_menu.h"
#include "system_settings.h"
#include "mp3_loudness.h"
#include <new>
#include <strings.h>

                                                                           
                                                                        
SET_LOOP_TASK_STACK_SIZE(28672);

namespace {
constexpr int MAX_TRACKS=64,PATH_LEN=128,ROWS=6,ROW_H=14;
constexpr char ENERGY_NOTICE[]="Energy saving ON / audio paused";
constexpr char FIVE_NOTICE[]="5V peripherals OFF / audio paused";
char tracks[MAX_TRACKS][PATH_LEN]={};int trackCount=0,current=-1;
bool limited=false,ready=false,leaving=false,canvasReady=false;
bool playIntent=false,paused=false,priming=false,finished=false;
AudioRetry speakerRetry;
constexpr const char* AUDIO_RETRY_NOTICE="Audio interrupted; reconnecting";
uint16_t bright=0xfe60,muted=0x9300;
uint8_t volume=100,savedVolume=100;bool loudnessBoost=true;MP3Loudness::Limiter loudness;
bool musicLED=true,settingsOpen=false,brightnessEditing=false,settingsReturnNow=false,prefsDirty=false;
uint8_t ledBrightness=15;uint32_t prefsChanged=0,lastListFrame=0;
uint32_t systemRevision=UINT32_MAX;bool musicLease=false;
ClassicList::State motion,settingsMotion;int& selected=motion.cursor;
MP3::Engine* engine=nullptr;MP3::Ring* ring=nullptr;File song;
portMUX_TYPE pcmMux=portMUX_INITIALIZER_UNLOCKED;
bool audible=false;uint64_t consumed=0;
constexpr uint32_t PCM_START=3072;constexpr uint8_t START_PERCENT=15;
bool trackPrepared=false,oledDirty=true;
uint32_t outputRate=44100,lastUI=0,lastOLED=0,lastMeta=0;bool dirty=true,fresh=true;
int regionTop=-1;
TFT_eSprite canvas(&tft);TFT_eSprite listCanvas(&tft);bool listCanvasReady=false;
char notice[80]={},bootError[104]={};
KeyCode repeatKey=KEY_NONE,seekKey=KEY_NONE;uint32_t repeatAt=0,seekSince=0,lastSeek=0;
bool seeking=false,seekWasPlaying=false;uint64_t seekCursor=0;
bool nowPlaying=false,forceScreen=false,oledList=false;
DiagnosticSignal fpc[4];uint32_t lastFPC=0,lastLED=0,drainAt=0;uint16_t musicPeak=0;MP3MusicLED::Envelope musicLight;
uint32_t volumeReleased=0,lastVolumeFrame=0,lastIndex=0;
OLEDMarquee titleMarquee;char tftTitle[PATH_LEN]={};int titleOffset=-1;

MP3Spectrum::Capture spectrumCapture;MP3Spectrum::Analyzer spectrumAnalyzer;
MP3Spectrum::Envelope spectrumEnvelope;int16_t spectrumInput[MP3Spectrum::N]={};
uint8_t spectrumTarget[MP3Spectrum::BANDS]={};uint32_t lastAnalysis=0,lastEnvelope=0,lastSpectrumPaint=0;
int lastButtons=-1;bool paintedPlaying=false;
char oledTitle[PATH_LEN]={},oledState[24]={};bool volumeOverlay=false;
KeyCode volumeKey=KEY_NONE;uint32_t volumeRepeat=0,lastOLEDFrame=0;
int oledLevel=-1,oledMode=-1,oledProgress=-1,oledVolume=-1;
uint32_t oledSecond=UINT32_MAX;uint64_t oledTotal=UINT64_MAX;bool oledEstimate=false;
int animatedVolume=100;uint32_t volumeFrame=0;


const char* base(const char* path){const char* p=strrchr(path,'/');return p?p+1:path;}
uint64_t clockMs(){return uint64_t(esp_timer_get_time())/1000;}
void text(int x,int y,const char* s,uint16_t c,int size=1){
    if(regionTop>=0){canvas.setTextFont(1);canvas.setTextSize(size);canvas.setTextColor(c==bright?1:2,0);canvas.setCursor(x-8,y-regionTop);canvas.print(s);}
    else {tft.setTextFont(1);tft.setTextSize(size);tft.setTextColor(c,TFT_BLACK);tft.setCursor(x,y);tft.print(s);}
}
void beginRegion(int y,int height){if(canvasReady){canvas.resetViewport();canvas.fillSprite(0);regionTop=y;}else{tft.resetViewport();tft.fillRect(8,y,304,height,TFT_BLACK);tft.setViewport(8,y,304,height,false);}}
void endRegion(int y,int height){if(canvasReady){canvas.resetViewport();DisplayTransfer::push(canvas,8,y,0,0,304,height);regionTop=-1;}else tft.resetViewport();}
uint16_t ink(uint16_t c){return c==TFT_BLACK?0:c==bright?1:c==muted?2:c==0xffe0?3:c==0x07e0?4:5;}
void box(int x,int y,int w,int h,uint16_t c,bool filled=true){if(regionTop>=0){if(filled)canvas.fillRect(x-8,y-regionTop,w,h,ink(c));else canvas.drawRect(x-8,y-regionTop,w,h,ink(c));}else{if(filled)tft.fillRect(x,y,w,h,c);else tft.drawRect(x,y,w,h,c);}}
void stroke(int x,int y,int xx,int yy,uint16_t c){if(regionTop>=0)canvas.drawLine(x-8,y-regionTop,xx-8,yy-regionTop,ink(c));else tft.drawLine(x,y,xx,yy,c);}
void circle(int x,int y,int r,uint16_t c,bool filled){if(regionTop>=0){if(filled)canvas.fillCircle(x-8,y-regionTop,r,ink(c));else canvas.drawCircle(x-8,y-regionTop,r,ink(c));}else{if(filled)tft.fillCircle(x,y,r,c);else tft.drawCircle(x,y,r,c);}}
void triangle(int x,int y,int xx,int yy,int xxx,int yyy,uint16_t c){if(regionTop>=0)canvas.fillTriangle(x-8,y-regionTop,xx-8,yy-regionTop,xxx-8,yyy-regionTop,ink(c));else tft.fillTriangle(x,y,xx,yy,xxx,yyy,c);}
void paintOLED(bool force);
void wrapped(int y,const char* s){const size_t n=strlen(s);for(size_t p=0;p<n&&y<200;p+=48,y+=14){char row[49];strlcpy(row,s+p,sizeof(row));text(12,y,row,bright);}}
void tell(const char* s){strlcpy(notice,s,sizeof(notice));dirty=oledDirty=true;}
void syncSystemSettings(){
    const uint32_t revision=SystemSettings::revision();if(systemRevision==revision)return;
    systemRevision=revision;const auto& theme=UITheme::get(SystemSettings::get().theme);
    bright=theme.light;muted=theme.dim;
    if(!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled()&&(!strcmp(notice,ENERGY_NOTICE)||!strcmp(notice,FIVE_NOTICE)))notice[0]=0;
                                                                                   
    if(canvasReady){canvas.setPaletteColor(1,bright);canvas.setPaletteColor(2,muted);}
    if(listCanvasReady){listCanvas.setPaletteColor(1,bright);listCanvas.setPaletteColor(2,muted);}
    fresh=dirty=forceScreen=oledDirty=true;SystemUI::invalidate();
}
void timeText(uint64_t ms,char* out,size_t cap){uint64_t sec=ms/1000;snprintf(out,cap,"%02u:%02u:%02u",unsigned(min(sec/3600,uint64_t(999))),unsigned(sec/60%60),unsigned(sec%60));}
uint32_t queued(){portENTER_CRITICAL(&pcmMux);uint32_t n=ring?ring->size():0;portEXIT_CRITICAL(&pcmMux);return n;}
void gate(bool on,bool clear=false){portENTER_CRITICAL(&pcmMux);audible=on;if(!on||clear){spectrumCapture.clear();}if(clear){if(ring)ring->clear();consumed=0;loudness.reset();}portEXIT_CRITICAL(&pcmMux);}
uint64_t position(){portENTER_CRITICAL(&pcmMux);const uint64_t n=consumed;portEXIT_CRITICAL(&pcmMux);return engine&&engine->playable()?min(engine->durationMs(),engine->startMs()+n*1000/outputRate):0;}
int32_t audioRead(uint8_t* data,int32_t length) {
    if(!data||length<=0)return 0;
    memset(data,0,length);
    portENTER_CRITICAL(&pcmMux);
    if(audible&&ring) {
        const uint32_t requested=length/4,n=min(requested,ring->size());
        for(uint32_t i=0;i<n;++i){MP3::Frame f;ring->pop(&f,1);const int16_t mono=loudness.process(f.left,f.right,volume,loudnessBoost);f.left=f.right=mono;const uint16_t peak=mono<0?uint16_t(-int32_t(mono)):uint16_t(mono);if(peak>musicPeak)musicPeak=peak;memcpy(data+i*4,&f,4);spectrumCapture.feed(f.left,f.right,outputRate);}
        consumed+=n;
    }
    portEXIT_CRITICAL(&pcmMux);return length;
}
bool readAt(void* p,uint32_t offset,uint8_t* dest,size_t length){File& f=*(File*)p;return f&&(f.position()==offset||f.seek(offset))&&f.read(dest,length)==length;}
void saveVolume(){if(volume==savedVolume)return;Preferences p;if(p.begin("bpc-mp3-s3",false)){if(p.putUChar("volume_v3",volume))savedVolume=volume;p.end();}}
void setVolume(int n){portENTER_CRITICAL(&pcmMux);volume=constrain(n,0,100);portEXIT_CRITICAL(&pcmMux);dirty=true;}
void silence(){gate(false);MP3Speaker::setPlaying(false);}
void audioFailure(){char text[104];snprintf(text,sizeof(text),"Audio retry: %.88s",MP3Speaker::error());tell(text);}
void seekTo(uint64_t ms){if(!engine||!engine->playable())return;silence();gate(false,true);if(engine->seek(ms,outputRate)){priming=true;finished=false;}dirty=true;}
void pausePlayback(){if(!playIntent)return;playIntent=false;paused=true;silence();dirty=oledDirty=true;}
bool playbackAllowed(){
    if(!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled())return true;
    tell(SystemSettings::energySaving()?ENERGY_NOTICE:FIVE_NOTICE);return false;
}
void resumePlayback(){
    if(!playbackAllowed())return;
    if(finished)seekTo(0);
    playIntent=true;paused=false;priming=true;notice[0]=0;dirty=oledDirty=true;
}
void enforceEnergyPolicy(){
    if(!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled())return;
    if(playIntent||MP3Speaker::playing()||seeking){
        silence();playIntent=false;paused=current>=0;priming=seeking=false;
        seekKey=repeatKey=KEY_NONE;seekWasPlaying=false;
        tell(SystemSettings::energySaving()?ENERGY_NOTICE:FIVE_NOTICE);
    }
}
void stopTrack(){silence();playIntent=paused=finished=false;seekKey=KEY_NONE;seeking=false;if(engine&&engine->playable()&&!engine->error()[0])seekTo(0);priming=false;saveVolume();dirty=true;}
void openTrack(int index,bool play) {
    if(!engine||!ring||index<0||index>=trackCount)return;
    play=play&&!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled();
    silence();gate(false,true);song.close();current=index;selected=index;trackPrepared=false;drainAt=0;playIntent=play;paused=!play;finished=false;priming=true;notice[0]=0;
    song=SD.open(tracks[index],FILE_READ);
    if(!song||song.isDirectory()){playIntent=false;priming=false;tell("Cannot open track / SD removed?");return;}
    if(!engine->open({&song,uint32_t(song.size()),readAt})){playIntent=false;priming=false;tell(engine->error());}
    dirty=true;motion.reset(selected);
}
void openSettings();
void playSelected() {
    if(selected==trackCount){S3Board::setScreenEnabled(false);return;}
    if(selected==trackCount+1){openSettings();return;}
    if(!playbackAllowed())return;
    if(selected!=current || !engine || engine->error()[0] || !song){openTrack(selected,true);return;}
    if(playIntent){pausePlayback();return;}
    resumePlayback();
}
void nextTrack(int direction){if(!trackCount)return;const bool play=current<0||playIntent;int i=current>=0?current:selected;i=(i+direction+trackCount)%trackCount;openTrack(i,play);}
void scanMusic() {
    stopTrack();song.close();current=-1;trackCount=selected=0;limited=false;
    if(!mountSD()){tell("No SD card. Insert card, R rescan");return;}
    if(!SD.exists("/music"))SD.mkdir("/music");
    File root=SD.open("/music");if(!root||!root.isDirectory()){tell("Cannot open /music");return;}
    for(File f=root.openNextFile();f;f=root.openNextFile()) {
        const char* name=base(f.name());const char* dot=strrchr(name,'.');
        if(!f.isDirectory()&&dot&&!strcasecmp(dot,".mp3")) {
            if(trackCount>=MAX_TRACKS||strlen(name)+8>=PATH_LEN)limited=true;
            else snprintf(tracks[trackCount++],PATH_LEN,"/music/%s",name);
        }f.close();delay(0);
    }
    for(int i=1;i<trackCount;++i){char item[PATH_LEN];strlcpy(item,tracks[i],sizeof(item));int j=i;while(j>0&&strcasecmp(tracks[j-1],item)>0){memcpy(tracks[j],tracks[j-1],PATH_LEN);--j;}memcpy(tracks[j],item,PATH_LEN);}
    notice[0]=0;motion.reset(selected);fresh=dirty=true;
}
void savePlayerSettings();
void exitApp(){savePlayerSettings();if(leaving)return;silence();MP3Speaker::stop();S3Board::cancelMenuHaptic();StatusLED::endTest();song.close();saveVolume();if(AppBoot::returnToShell(bootError,sizeof(bootError)))leaving=true;else{ready=false;tft.fillScreen(TFT_BLACK);wrapped(60,bootError);}}
void audioPump() {
    if(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled()||!engine||!song||current<0)return;
    if(engine->error()[0]){if(playIntent||priming){silence();playIntent=priming=false;tell(engine->error());}return;}
    if(!trackPrepared) {
        engine->indexStep(16);
        if(!engine->playable()||(!engine->indexed()&&engine->indexingPercent()<START_PERCENT))return;
        if(!engine->seek(0,outputRate))return;
        trackPrepared=true;dirty=true;
    }
    if(!playIntent&&!priming)return;
    const uint32_t start=micros();
    for(int chunk=0;chunk<8 && uint32_t(micros()-start)<8000;++chunk) {
        uint32_t free;portENTER_CRITICAL(&pcmMux);free=ring->free();portEXIT_CRITICAL(&pcmMux);
        if(!free)break;
        MP3::Frame block[256];const size_t n=engine->render(block,min(free,256U));
        if(!n)break;
        portENTER_CRITICAL(&pcmMux);ring->push(block,n);portEXIT_CRITICAL(&pcmMux);
    }
    const uint32_t n=queued();
                                                                                           
    if(!engine->indexed()&&n>=PCM_START&&uint32_t(millis()-lastIndex)>=100){
        engine->indexStep(4);lastIndex=millis();if(engine->indexed())dirty=true;
    }
    if(priming&&(n>=PCM_START||engine->ended()))priming=false;
    if(playIntent&&!priming){
        if(!MP3Speaker::ready()){
            gate(false);
            if(!speakerRetry.due(millis()))return;
            if(!MP3Speaker::begin(audioRead)){
                Serial.println(MP3Speaker::error());speakerRetry.defer(millis());audioFailure();return;
            }
        }
        if(MP3Speaker::setPlaying(true)){
            gate(true);speakerRetry.reset();
            if(!strcmp(notice,AUDIO_RETRY_NOTICE)||!strncmp(notice,"Audio retry:",12)){notice[0]=0;dirty=true;}
        }else{
            gate(false);Serial.println(MP3Speaker::error());
            speakerRetry.defer(millis());audioFailure();
        }
    }
    if(n)drainAt=0;
    if(playIntent&&!n&&engine->ended()) {
        if(!drainAt)drainAt=millis();if(uint32_t(millis()-drainAt)<100)return;
        silence();playIntent=false;finished=true;dirty=true;
        if(current+1<trackCount)openTrack(current+1,true);
    }
}
const char* stateName(){if(notice[0])return notice;if(current<0)return "SELECT A TRACK";if(engine->error()[0])return "TRACK ERROR";if(!trackPrepared)return "READING TRACK";if(seeking)return "SEEKING";if(priming&&playIntent)return "BUFFERING";if(finished)return "FINISHED";if(playIntent&&!MP3Speaker::playing())return "STARTING AUDIO";return playIntent?"PLAYING":paused?"PAUSED":"STOPPED";}
void stateLine(char* out,size_t cap){
    if(current>=0&&engine&&!engine->error()[0]&&!trackPrepared)snprintf(out,cap,"READING TRACK %u%% / 15%%",engine->indexingPercent());
    else strlcpy(out,stateName(),cap);
}
void durationText(char* out,size_t cap){
    const uint64_t ms=engine&&current>=0?engine->displayDurationMs():0;
    if(!ms){strlcpy(out,current>=0?"--:--:--":"00:00:00",cap);return;}
    if(engine->durationEstimated()){if(cap>1){out[0]='~';timeText(ms,out+1,cap-1);}}
    else timeText(ms,out,cap);
}
                                                                      
const char* listLabel(int index){
    static char label[23];if(index==trackCount)return "Turn main display OFF";if(index==trackCount+1)return "Player settings";
    const char* name=base(tracks[index]);strlcpy(label,name,sizeof(label));
    if(strlen(name)>=sizeof(label)){label[19]='.';label[20]='.';label[21]='.';}return label;
}
const char* settingsLabel(int index){
    static char label[24];switch(index){
    case 0:return musicLED?"Music LEDs ON":"Music LEDs OFF";
    case 1:snprintf(label,sizeof(label),"LED brightness %u%%",ledBrightness);return label;
    case 2:return SystemSettings::hapticsPreferred()?(SystemSettings::energySaving()?"Vibration ON / paused":"Vibration ON"):"Vibration OFF";
    case 3:return loudnessBoost?"Loudness +6dB":"Loudness normal";
    default:return "Back";
    }
}
void drawClassic(bool settings){
 char metadata[80];snprintf(metadata,sizeof(metadata),"VOL %u%% / %s",volume,settings?(brightnessEditing?"TURN TO ADJUST":"ENTER CHANGE / ESC BACK"):stateName());
 if(!settings&&!trackCount&&!notice[0])strlcpy(metadata,"NO TRACKS IN /MUSIC / R RESCAN",sizeof(metadata));
 WheelMenu::draw(settings?settingsMotion:motion,settings?5:trackCount+2,settings?settingsLabel:listLabel,bright,SystemSettings::get().menuSize,0,24,320,216,settings?"PLAYER SETTINGS":"MUSIC","",metadata);
}
void savePlayerSettings(){
    if(!prefsDirty)return;Preferences p;if(p.begin("bpc-mp3-s3",false)){
        bool a=p.putUChar("led_on",musicLED?1:0)==1,b=p.putUChar("led_pct",ledBrightness)==1,c=p.putUChar("loudness",loudnessBoost?1:0)==1;p.end();if(a&&b&&c)prefsDirty=false;
    }
}
void settingsChanged(){prefsDirty=true;prefsChanged=millis();dirty=forceScreen=oledDirty=true;}
void openSettings(){settingsReturnNow=nowPlaying;settingsOpen=true;volumeOverlay=false;volumeKey=KEY_NONE;brightnessEditing=false;settingsMotion.reset();S3Board::cancelMenuHaptic();repeatKey=KEY_NONE;fresh=dirty=forceScreen=true;}
void closeSettings(){savePlayerSettings();settingsOpen=false;brightnessEditing=false;nowPlaying=settingsReturnNow;fresh=dirty=forceScreen=true;}
void settingsKey(KeyCode key){
    if(key==KEY_ESC){if(brightnessEditing){brightnessEditing=false;dirty=true;}else closeSettings();return;}
    if(key==KEY_S||key==KEY_X){
        if(brightnessEditing){ledBrightness=constrain(int(ledBrightness)+(key==KEY_S?1:-1),0,15);settingsChanged();}
        else{settingsMotion.step(key==KEY_S?-1:1,5);dirty=true;}return;
    }
    if((key==KEY_Z||key==KEY_C)&&settingsMotion.cursor==1){ledBrightness=constrain(int(ledBrightness)+(key==KEY_C?1:-1),0,15);settingsChanged();return;}
    if(key!=KEY_ENTER)return;
    if(settingsMotion.cursor==0){musicLED=!musicLED;settingsChanged();}
    else if(settingsMotion.cursor==1){brightnessEditing=!brightnessEditing;dirty=true;}
    else if(settingsMotion.cursor==2){if(!SystemSettings::setHapticsEnabled(!SystemSettings::hapticsPreferred()))tell("Cannot save system vibration");dirty=true;}
    else if(settingsMotion.cursor==3){portENTER_CRITICAL(&pcmMux);loudnessBoost=!loudnessBoost;loudness.reset();portEXIT_CRITICAL(&pcmMux);settingsChanged();}
    else closeSettings();
}
void listRows(){drawClassic(false);}
void paint(){drawClassic(settingsOpen);fresh=dirty=false;lastUI=millis();}

int buttonMask(){return (Keypad.isPressed(KEY_Z)?1:0)|(Keypad.isPressed(KEY_ENTER)?2:0)|(Keypad.isPressed(KEY_C)?4:0);}
void spectrumTick(){
    const uint32_t now=millis();
    if(!nowPlaying||volumeOverlay)return;
    if(!playIntent||!MP3Speaker::playing())memset(spectrumTarget,0,sizeof(spectrumTarget));
    else if(uint32_t(now-lastAnalysis)>=120&&queued()>=2560){
        uint32_t rate=0;portENTER_CRITICAL(&pcmMux);bool got=spectrumCapture.take(spectrumInput,rate);portEXIT_CRITICAL(&pcmMux);
        if(got){spectrumAnalyzer.analyze(spectrumInput,rate,spectrumTarget);lastAnalysis=now;}
    }
    if(uint32_t(now-lastAnalysis)>350)memset(spectrumTarget,0,sizeof(spectrumTarget));
    if(uint32_t(now-lastEnvelope)>=80){spectrumEnvelope.step(spectrumTarget,now);lastEnvelope=now;}
}
void paintNowPlaying(){WheelMenu::leave();
    const uint32_t now=millis();const bool all=fresh;
    if(all){tft.resetViewport();tft.fillScreen(TFT_BLACK);SystemUI::invalidate();tft.drawRect(0,0,320,240,muted);text(12,229,"ENC volume TAB list G settings 2 OLED",muted);}
    const char* title=current>=0?base(tracks[current]):selected<trackCount?base(tracks[selected]):"PLAYER SETTINGS";
    if(strcmp(title,tftTitle)){strlcpy(tftTitle,title,sizeof(tftTitle));titleMarquee.reset(strlen(title)*12,now,296,40);titleOffset=-1;}
    const int offset=titleMarquee.offset(now);
    if(all||dirty||uint32_t(now-lastMeta)>=500||offset!=titleOffset){
        beginRegion(25,26);text(12,25,"MP3 PLAYER",bright);if(loudnessBoost)text(100,25,"+6dB",muted);char row[48];
        snprintf(row,sizeof(row),"VOL %u%%",volume);text(254,25,row,muted);
                                                                                        
        const int width=strlen(tftTitle)*12,x=width<=296?160-width/2:12-offset;
        if(canvasReady)canvas.setViewport(4,8,296,18,false);else tft.setViewport(12,33,296,18,false);
        text(x,35,tftTitle,bright,2);
        endRegion(25,26);titleOffset=offset;
    }
    if(all||dirty||uint32_t(now-lastMeta)>=500){
        beginRegion(130,28);char elapsed[16],duration[16];timeText(position(),elapsed,sizeof(elapsed));
        const uint64_t total=engine&&current>=0?engine->displayDurationMs():0;
        durationText(duration,sizeof(duration));text(12,132,elapsed,bright);text(306-int(strlen(duration))*6,132,duration,muted);
        box(12,147,296,6,muted,false);const int progress=total?int(position()*292/total):0;
        if(progress)box(14,149,progress,2,bright);circle(14+progress,150,2,bright,true);endRegion(130,28);lastMeta=now;
    }
    if(all||((!playIntent||queued()>=2048)&&uint32_t(now-lastSpectrumPaint)>=80)){
        beginRegion(52,76);char state[49];stateLine(state,sizeof(state));text(12,53,state,muted);
        for(unsigned i=0;i<MP3Spectrum::BANDS;++i){const int x=19+i*24,h=spectrumEnvelope.level[i]*51/255,peak=spectrumEnvelope.peak[i]*51/255;
            if(h)box(x,121-h,18,h,bright);box(x,122,18,1,muted);if(peak)box(x,119-peak,18,1,bright);}
        endRegion(52,76);lastSpectrumPaint=now;
    }
    const int mask=buttonMask();
    if(all||mask!=lastButtons||paintedPlaying!=playIntent){
        beginRegion(162,62);
        for(int i=0;i<3;++i){const int x=64+i*96;const bool pressed=mask&(1<<i);const uint16_t colour=pressed?TFT_BLACK:bright;
            circle(x,188,23,pressed?0xffe0:muted,pressed);
            if(i==0){box(x-10,181,3,14,colour);triangle(x+6,179,x+6,197,x-7,188,colour);}
            else if(i==2){box(x+7,181,3,14,colour);triangle(x-6,179,x-6,197,x+7,188,colour);}
            else if(playIntent){box(x-7,178,5,20,colour);box(x+2,178,5,20,colour);}
            else triangle(x-6,177,x-6,199,x+10,188,colour);
        }
        text(61,214,"Z",muted);text(145,214,"ENTER",muted);text(253,214,"C",muted);endRegion(162,62);
        lastButtons=mask;paintedPlaying=playIntent;
    }
    fresh=dirty=false;lastUI=now;
}
void paintVolume(){
    beginRegion(74,90);box(18,74,284,90,bright,false);text(30,82,"VOLUME",bright);
    char number[12];snprintf(number,sizeof(number),"%u%%",unsigned(volume));text(130,103,number,bright,2);
    const int filled=(animatedVolume*16+99)/100;
    for(int i=0;i<16;++i)box(30+i*16,133,12,17,i<filled?bright:muted,i<filled);
    text(78,153,"D decrease / F increase",muted);endRegion(74,90);lastVolumeFrame=millis();
}
                                                                                           
void paintOLED(bool force=false) {
    if(!oledOK)return;
    const uint32_t now=millis();force=force||oledDirty;
    const bool overlay=volumeOverlay;
    if(uint32_t(now-lastOLEDFrame)<(overlay?100U:250U))return;
    if(playIntent&&MP3Speaker::playing()&&queued()<PCM_START)return;
    lastOLEDFrame=now;oledDirty=false;
    if(volumeOverlay){
        if(!force&&oledMode==1&&oledLevel==animatedVolume&&oledVolume==volume)return;
        display.clearDisplay();display.setTextColor(SSD1306_WHITE);display.setTextWrap(false);
        display.setTextSize(1);display.setCursor(0,4);display.print("VOLUME");
        char number[8];snprintf(number,sizeof(number),"%3u%%",unsigned(volume));display.setTextSize(2);display.setCursor(80,0);display.print(number);
        const int filled=(animatedVolume*16+99)/100;
        for(int i=0;i<16;++i){const int x=i*8;display.drawRect(x,20,6,12,SSD1306_WHITE);if(i<filled)display.fillRect(x+1,21,4,10,SSD1306_WHITE);}
        presentOLED();oledMode=1;oledLevel=animatedVolume;oledVolume=volume;return;
    }
    if(oledList){
        display.clearDisplay();display.setTextColor(SSD1306_WHITE);display.setTextSize(1);display.setTextWrap(false);
        display.setCursor(0,0);display.print("TRACKS ");display.print(trackCount?selected+1:0);display.print('/');display.print(trackCount);
        for(int n=0;n<2;++n){int i=selected+n;if(i>=trackCount)break;char title[21];strlcpy(title,base(tracks[i]),sizeof(title));
            display.setCursor(0,11+n*10);display.print(n==0?">":" ");display.print(title);}
        if(!trackCount){display.setCursor(0,12);display.print("NO MP3 IN /music");}
        presentOLED();oledMode=3;return;
    }
    const char* title=current>=0?base(tracks[current]):"BUILT-IN SPEAKER";
    const uint64_t at=position(),total=engine&&current>=0?engine->displayDurationMs():0;
    const uint32_t second=at/1000;const bool estimated=engine&&current>=0&&engine->durationEstimated();
    const int progress=total?int(min(uint64_t(126),at*126/total)):0;
    char state[24];
    if(current>=0&&!trackPrepared)snprintf(state,sizeof(state),"READ %u/15%%",engine->indexingPercent());
    else strlcpy(state,stateName(),sizeof(state));
    if(!force&&oledMode==0&&!strcmp(title,oledTitle)&&!strcmp(state,oledState)&&second==oledSecond&&
       total/1000==oledTotal&&estimated==oledEstimate&&progress==oledProgress&&volume==oledVolume)return;
    display.clearDisplay();display.setTextColor(SSD1306_WHITE);display.setTextWrap(false);display.setTextSize(1);
    char name[22];strlcpy(name,title,sizeof(name));if(strlen(title)>21)memcpy(name+18,"...",4);
    display.setCursor(0,0);display.print(name);
    char elapsed[16],duration[16];timeText(at,elapsed,sizeof(elapsed));durationText(duration,sizeof(duration));
    display.setCursor(0,9);display.print(elapsed);display.setCursor(53,9);display.print('/');display.setCursor(64,9);display.print(duration);
    char shortState[15];strlcpy(shortState,state,sizeof(shortState));display.setCursor(0,18);display.print(shortState);
    char percent[8];snprintf(percent,sizeof(percent),"%u%%",unsigned(volume));display.setCursor(128-int(strlen(percent))*6,18);display.print(percent);
    display.drawRect(0,27,128,5,SSD1306_WHITE);if(progress)display.fillRect(1,28,progress,3,SSD1306_WHITE);
    presentOLED();strlcpy(oledTitle,title,sizeof(oledTitle));strlcpy(oledState,state,sizeof(oledState));
    oledMode=0;oledLevel=-1;oledSecond=second;oledTotal=total/1000;oledEstimate=estimated;oledProgress=progress;oledVolume=volume;
}
void volumeHolds() {
    if(settingsOpen)return;
                                                                              
    if(volumeOverlay&&uint32_t(millis()-volumeFrame)>=30){
        animatedVolume+=constrain(int(volume)-animatedVolume,-4,4);volumeFrame=millis();}
    const bool a=Keypad.isPressed(KEY_D),d=Keypad.isPressed(KEY_F);
    if(!a&&!d) {
        if(volumeKey!=KEY_NONE){volumeKey=KEY_NONE;volumeReleased=millis();}
        if(volumeOverlay&&uint32_t(millis()-volumeReleased)>=1000){
            volumeOverlay=false;fresh=dirty=forceScreen=true;oledDirty=true;}
        return;
    }
    if(!volumeOverlay){volumeOverlay=true;oledLevel=-1;animatedVolume=volume;oledDirty=true;}
    if(a==d)return;
    const KeyCode key=a?KEY_D:KEY_F;
    if(volumeKey!=key){volumeKey=key;volumeRepeat=millis()+350;}
    else if(int32_t(millis()-volumeRepeat)>=0){setVolume(int(volume)+(a?-5:5));volumeRepeat=millis()+120;forceScreen=true;}
}
void onKey(KeyCode key) {
    if(leaving)return;
    if(settingsOpen){settingsKey(key);return;}
    if(key==KEY_ESC&&!displaysReady()){S3Board::setScreenEnabled(true);return;}
    if(key==KEY_ESC){if(nowPlaying){nowPlaying=false;fresh=dirty=forceScreen=true;}else exitApp();return;}
    if(!ready)return;
    if(key==KEY_G){openSettings();return;}
    if(key==KEY_TAB){S3Board::cancelMenuHaptic();repeatKey=KEY_NONE;nowPlaying=!nowPlaying;fresh=dirty=forceScreen=true;oledDirty=true;return;}
    if(key==KEY_S||key==KEY_X){
        if(nowPlaying&&!oledList){nowPlaying=false;fresh=forceScreen=true;}
        motion.step(key==KEY_S?-1:1,oledList?max(1,trackCount):trackCount+2);
        repeatKey=key;repeatAt=millis()+400;dirty=oledDirty=true;return;
    }
    if(key==KEY_R){scanMusic();oledDirty=true;}
    else if(key==KEY_BACK)stopTrack();
    else if(key==KEY_ENTER){if(oledList&&selected>=trackCount)return;seekKey=KEY_NONE;seeking=false;if(nowPlaying&&!oledList&&current>=0)selected=current;playSelected();oledList=false;oledDirty=true;}
    else if(key==KEY_D||key==KEY_F){
        if(!volumeOverlay)animatedVolume=volume;
        setVolume(int(volume)+(key==KEY_D?-5:5));volumeOverlay=true;oledLevel=-1;
        volumeKey=key;volumeRepeat=millis()+350;forceScreen=true;oledDirty=true;
    }else if(key==KEY_Z||key==KEY_C){seekKey=key;seekSince=lastSeek=millis();seeking=false;}
}
void fpcTick(){
    const uint32_t now=millis();if(uint32_t(now-lastFPC)<10)return;lastFPC=now;
    uint8_t bits;if(!S3Board::readFPC(bits))return;
    for(int i=0;i<3;++i)if(fpc[i].sample(bits&(1u<<i),now)&&!fpc[i].stable){
        if(i==0){seekKey=KEY_NONE;seeking=false;nextTrack(-1);}
        else if(i==1){if(!oledOK)tell("OLED not detected / I2C 3C or 3D");oledList=!oledList;if(oledList&&selected>=trackCount)motion.reset(current>=0?current:0);oledDirty=true;lastOLEDFrame=now-250;}
        else if(i==2){if(oledList){playSelected();oledList=false;oledDirty=true;}else if(playIntent)pausePlayback();else if(current>=0)resumePlayback();else playSelected();}
        dirty=true;
    }
}
void ledTick(){
    const uint32_t now=millis();if(uint32_t(now-lastLED)<40)return;lastLED=now;
    portENTER_CRITICAL(&pcmMux);uint16_t peak=musicPeak;musicPeak=0;portEXIT_CRITICAL(&pcmMux);
    const bool active=musicLED&&ledBrightness&&!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled()&&playIntent&&MP3Speaker::playing();
    auto frame=musicLight.sample(peak,active,now);
    if(!active){if(musicLease){StatusLED::endTest();musicLease=false;}return;}
    for(auto* color:{&frame.first,&frame.second}){color->r=uint16_t(color->r)*ledBrightness/15;color->g=uint16_t(color->g)*ledBrightness/15;color->b=uint16_t(color->b)*ledBrightness/15;}
    StatusLED::applicationFrame(frame);musicLease=true;
}

void holds() {
    const uint32_t now=millis();
    if(repeatKey!=KEY_NONE){if(!Keypad.isPressed(repeatKey))repeatKey=KEY_NONE;else if(int32_t(now-repeatAt)>=0){const auto key=repeatKey;onKey(key);repeatAt=now+90;}}
    if(seekKey==KEY_NONE)return;
    if(!Keypad.isPressed(seekKey)) {
        if(!seeking)nextTrack(seekKey==KEY_Z?-1:1);
        else {seeking=false;playIntent=seekWasPlaying;paused=!playIntent;priming=true;dirty=true;}
        seekKey=KEY_NONE;return;
    }
    if(uint32_t(now-seekSince)>=500 && current>=0&&song&&engine&&engine->playable() && uint32_t(now-lastSeek)>=250) {
        if(!seeking){seekWasPlaying=playIntent;seekCursor=position();seeking=true;playIntent=false;}
        const uint64_t step=uint32_t(now-seekSince)>3000?15000:5000;
        seekCursor=seekKey==KEY_Z?(seekCursor>step?seekCursor-step:0):min(seekCursor+step,engine->durationMs()?engine->durationMs()-1:0);
        seekTo(seekCursor);playIntent=false;lastSeek=now;dirty=true;
    }
}
}
void setup() {

    SystemSettings::begin();ClockService::begin();
    Serial.begin(115200);ready=AppBoot::armShellReturn(bootError,sizeof(bootError));
    SystemSettings::useApplicationSettings("bpc-mp3-s3");
    initDisplays();
    if(!displaysReady()){ready=false;return;}
    tft.setTextWrap(false,false);Keypad.begin();Keypad.setInputContext(BPCInput::Context::Default);
    syncSystemSettings();
    SystemUI::setRedraw([]{fresh=dirty=forceScreen=oledDirty=true;});
    if(!ready){wrapped(60,bootError);return;}
    Preferences p;if(p.begin("bpc-mp3-s3",true)){volume=p.getUChar("volume_v3",100);musicLED=p.getUChar("led_on",1)!=0;ledBrightness=p.getUChar("led_pct",15);loudnessBoost=p.getUChar("loudness",1)!=0;p.end();}if(volume>100)volume=100;if(ledBrightness>15)ledBrightness=15;volume=SharedAudio::volume(volume);savedVolume=volume;animatedVolume=volume;
    engine=new(std::nothrow)MP3::Engine;
    void* storage=heap_caps_malloc(sizeof(MP3::Ring),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!storage)storage=heap_caps_malloc(sizeof(MP3::Ring),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    auto* buffer=storage?new(storage)MP3::Ring:nullptr;
    portENTER_CRITICAL(&pcmMux);ring=buffer;portEXIT_CRITICAL(&pcmMux);
    if(!engine||!ring){tell("Not enough RAM for MP3 buffers");ready=false;wrapped(70,notice);return;}
    if(!MP3Speaker::begin(audioRead)){Serial.println(MP3Speaker::error());speakerRetry.defer(millis());audioFailure();}
    scanMusic();
    canvas.setColorDepth(4);canvasReady=canvas.createSprite(304,90)!=nullptr;
    if(canvasReady){canvas.setPaletteColor(0,TFT_BLACK);canvas.setPaletteColor(1,bright);canvas.setPaletteColor(2,muted);canvas.setPaletteColor(3,0xffe0);canvas.setPaletteColor(4,0x07e0);canvas.setPaletteColor(5,TFT_WHITE);canvas.setTextFont(1);canvas.setTextSize(1);canvas.setTextWrap(false,false);}
    listCanvas.setColorDepth(4);listCanvasReady=listCanvas.createSprite(304,144)!=nullptr;
    if(listCanvasReady){listCanvas.setPaletteColor(0,TFT_BLACK);listCanvas.setPaletteColor(1,bright);listCanvas.setPaletteColor(2,muted);}
    spectrumAnalyzer.begin();fresh=dirty=true;
}
void loop() {
    SystemUI::Frame systemFrame;
    if(AppKeyboardConsole::poll()){repeatKey=seekKey=volumeKey=KEY_NONE;dirty=oledDirty=forceScreen=true;}
    if(leaving){delay(10);return;}
    setOffscreenOLEDApplication(true);
    static bool hidden=false;syncSystemSettings();S3Board::poll();enforceEnergyPolicy();MP3Speaker::poll();
    const bool screenVisible=displaysReady();
    if(!screenVisible){hidden=true;}
    else if(hidden){hidden=false;fresh=dirty=forceScreen=oledDirty=true;SystemUI::invalidate();}
    for(int i=0;i<16&&Keypad.available()>0;++i){
        BPCInput::Event e;if(!Keypad.readInput(e))continue;
        if(e.kind==BPCInput::Kind::ModeChanged){
            repeatKey=seekKey=KEY_NONE;if(seeking){seeking=false;playIntent=seekWasPlaying;paused=!playIntent;priming=true;}
            dirty=oledDirty=true;forceScreen=true;continue;}
        if(e.pressed()){
            if(e.source==BPCInput::Source::Encoder){
                repeatKey=KEY_NONE;
                if(settingsOpen)settingsKey(brightnessEditing?(e.delta>0?KEY_S:KEY_X):(e.delta>0?KEY_X:KEY_S));
                else if((nowPlaying||!screenVisible)&&!oledList){
                    if(!volumeOverlay)animatedVolume=volume;
                    setVolume(int(volume)+int(e.delta)*5);volumeOverlay=true;volumeKey=KEY_NONE;volumeReleased=millis();oledLevel=-1;forceScreen=oledDirty=true;
                }else{
                    motion.step(e.delta,oledList?max(1,trackCount):trackCount+2);
                    dirty=oledDirty=true;
                }
            }else onKey(KeypadManager::legacyKey(e.key));
        }
    }
    if(ready){
        fpcTick();volumeHolds();holds();audioPump();ledTick();
        if(prefsDirty&&uint32_t(millis()-prefsChanged)>=1500)savePlayerSettings();
        bool listDue=false;if(uint32_t(millis()-lastListFrame)>=30){lastListFrame=millis();auto& state=settingsOpen?settingsMotion:motion;const bool moving=state.moving();state.animate();listDue=moving;}
        if(screenVisible)spectrumTick();paintOLED(dirty&&!volumeOverlay);
        if(!screenVisible){delay(1);return;}
        if(settingsOpen){if(fresh||((dirty||listDue)&&uint32_t(millis()-lastUI)>=30))paint();}
        else if(volumeOverlay){
            if(fresh){if(nowPlaying)paintNowPlaying();else paint();}
            if(forceScreen||uint32_t(millis()-lastVolumeFrame)>=60)paintVolume();
        }
        else if(nowPlaying){
            if(forceScreen||fresh||dirty||buttonMask()!=lastButtons||uint32_t(millis()-lastUI)>=40){
                if(forceScreen||fresh||!playIntent||!trackPrepared||queued()>=1536||buttonMask()!=lastButtons)paintNowPlaying();}
        }else if(fresh||((dirty||listDue||uint32_t(millis()-lastUI)>=500)&&uint32_t(millis()-lastUI)>=30))paint();
        forceScreen=false;
    }
    delay(1);
}
