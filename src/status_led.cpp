#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "status_led.h"
#include "s3_board.h"
#include "system_settings.h"
#include "led_policy.h"
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp32-hal-rmt.h>
#include <string.h>

namespace StatusLED {
namespace {
Pattern pattern;
bool game=false;uint32_t settingsRevision=UINT32_MAX;
bool initialized=false,manual=false,driverFailed=false,frameValid=false;
bool startupDone=false,newImage=false,haveImage=false,shellImage=false;
bool mountKnown=false,mountOK=false,calibrate=false;
bool contactKnown=false,contactCandidate=false,contactStable=false,presentLevel=false;
uint32_t contactAt=0,lastContact=0,lastFrame=0;
uint8_t imageHash[32]={};
Frame previous,application;bool applicationLease=false,suspended=false;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
bool sender=false;
#else
rmt_obj_t* sender=nullptr;
#endif

bool send(const Frame& input) {
    if(driverFailed)return false;
    if(!sender) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        sender=rmtInit(21,RMT_TX_MODE,RMT_MEM_NUM_BLOCKS_1,10000000);
#else
        sender=rmtInit(21,RMT_TX_MODE,RMT_MEM_64);
#endif
        if(!sender){driverFailed=true;Serial.println("Status LED: RMT initialization failed; shell continues.");return false;}
#if ESP_ARDUINO_VERSION_MAJOR < 3
        rmtSetTick(sender,100);
#endif
    }
    rmt_data_t symbols[49]={};
    const Color pixels[]={input.first,input.second};
    const uint8_t cap=uint16_t(SystemSettings::ledPercent(SystemSettings::get().ledLevel))*255/100;
    unsigned at=0;
    for(const auto& pixel:pixels) {
        const uint8_t grb[]={pixel.g,pixel.r,pixel.b};
        for(uint8_t value:grb) {
            if(value>MAX_LEVEL)value=MAX_LEVEL;value=uint16_t(value)*cap/MAX_LEVEL;
            for(unsigned bit=0;bit<8;++bit) {
                const bool one=value&(0x80u>>bit);
                symbols[at].level0=1;symbols[at].duration0=one?8:4;
                symbols[at].level1=0;symbols[at].duration1=one?4:8;
                ++at;
            }
        }
    }
    symbols[48].duration0=3000;symbols[48].duration1=1;                             
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if(!rmtWrite(21,symbols,49,20)) {
#else
    if(!rmtWriteBlocking(sender,symbols,49)) {
#endif
        driverFailed=true;Serial.println("Status LED: RMT write failed; LED state unconfirmed.");return false;
    }
    previous=input;frameValid=true;return true;
}
void checkImage() {
    const auto* description=esp_ota_get_app_description();
    if(!description)return;
                                                                                  
    shellImage=strncmp(description->project_name,"STERN_SHELL_V1",sizeof(description->project_name))==0;
    if(!shellImage)return;
    memcpy(imageHash,description->app_elf_sha256,32);
    uint8_t combined=0;for(uint8_t x:imageHash)combined|=x;
    if(!combined)return;
    haveImage=true;
    Preferences p;uint8_t saved[32]={};
    const bool opened=p.begin("bpc-led",true);
    const bool valid=opened&&p.getBytesLength("shell") ==32&&p.getBytes("shell",saved,32)==32;
    if(opened)p.end();
    newImage=!valid||memcmp(saved,imageHash,32)!=0;
}
void contacts(uint32_t now) {
    if(uint32_t(now-lastContact)<100u)return;
    lastContact=now;
    S3Board::MCPState m;
    if(!S3Board::inspectMCP(m)||(m.directionA&1u)==0)return;
    const bool raw=(m.pinsA&1u)!=0;
    if(!contactKnown) {
        contactKnown=true;contactCandidate=contactStable=raw;contactAt=now;
    }else {
        if(raw!=contactCandidate){contactCandidate=raw;contactAt=now;}
        if(uint32_t(now-contactAt)>=30u&&contactStable!=contactCandidate) {
            const bool wasMissing=contactStable!=presentLevel;
            contactStable=contactCandidate;
                                                                               
                                                                               
            if(wasMissing&&contactStable==presentLevel&&mountKnown&&!mountOK)mountKnown=false;
        }
    }
                                                                                
                                                                               
    if(calibrate){presentLevel=raw;contactCandidate=contactStable=raw;contactAt=now;calibrate=false;}
    pattern.missing=(mountKnown&&!mountOK)||(contactStable!=presentLevel);
}
}
void begin() {
    if(initialized)return;
    initialized=true;
    pattern.breathAt=lastFrame=lastContact=millis();
    checkImage();
    send(game||(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())?Frame{}:LEDPolicy::idle(SystemSettings::get().idleLED,millis()));
}
bool illuminated(){return frameValid&&!equal(previous,Frame{})&&SystemSettings::peripheral5VEnabled()&&!SystemSettings::energySaving();}
void gameMode(bool enabled){game=enabled;if(enabled){if(!initialized)begin();send({});}else frameValid=false;}
void poll() {
    if(!initialized||game)return;
    if(settingsRevision!=SystemSettings::revision()){settingsRevision=SystemSettings::revision();frameValid=false;}
    const uint32_t now=millis();
    contacts(now);
    if(pattern.green&&uint32_t(now-pattern.greenAt)>=2400u)pattern.green=false;
    if(suspended)return;
    if((SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())){if(!frameValid||!equal(previous,{}))send({});return;}
    if(manual||uint32_t(now-lastFrame)<20u)return;
    lastFrame=now;
    const auto& p=S3Board::power();const auto& c=S3Board::chargeControl();
    const bool valid=p.state==S3Board::BatteryState::Valid,usb=S3Board::usbCableKnown()&&S3Board::usbCableDetected();
    const bool finished=usb&&valid&&((p.chargerValid&&p.full)||(c.confirmed&&c.ceilingReached));
    const bool charging=usb&&valid&&c.confirmed&&!c.held&&p.chargerValid&&p.charging&&!p.full;
    const Frame wanted=finished||charging?LEDPolicy::charge(p.percent,finished,now):applicationLease?application:pattern.green||pattern.missing?pattern.render(now):LEDPolicy::idle(SystemSettings::get().idleLED,now);
    if(!frameValid||!equal(wanted,previous))send(wanted);
}
void sdMountResult(bool mounted) {
    mountKnown=true;mountOK=mounted;
    if(mounted) {
        S3Board::MCPState m;
        calibrate=!S3Board::inspectMCP(m)||(m.directionA&1u)==0;
        if(!calibrate) {
            presentLevel=(m.pinsA&1u)!=0;
            contactKnown=true;contactCandidate=contactStable=presentLevel;contactAt=millis();
        }
    }
    pattern.missing=!mounted;
    frameValid=false;
}
void startupComplete() {
    if(!initialized||startupDone)return;
    startupDone=true;
    if(!shellImage||!haveImage||!newImage)return;
    Preferences p;
    bool stored=false;
    if(p.begin("bpc-led",false)){stored=p.putBytes("shell",imageHash,32)==32;p.end();}
    pattern.updated(millis());frameValid=false;
    Serial.println(stored?
        "Status LED: new shell started; alternating GREEN, then CYAN breathing / RED if microSD unavailable. Brightness <=30%.":
        "Status LED: new shell started; GREEN indication. Image marker was not saved; it may repeat next boot.");
    poll();
}
bool testColor(uint8_t r,uint8_t g,uint8_t b) {
    if(!initialized)begin();
    if((SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())||suspended)return false;manual=true;
    return send({{r,g,b},{r,g,b}});
}
bool applicationFrame(const Frame& frame){
    if(!initialized)begin();application=frame;applicationLease=true;manual=false;
    if((SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())||suspended){if(!frameValid||!equal(previous,{}))return send({});return true;}
    lastFrame=millis()-20u;poll();return !driverFailed;
}
void sleepOff(){if(!initialized)begin();suspended=true;manual=false;applicationLease=false;send({});}

void endTest() {
    manual=false;applicationLease=false;frameValid=false;
    if(initialized){lastFrame=millis()-20u;poll();}
}
}
#endif
