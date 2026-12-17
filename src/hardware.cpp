#include "hardware.h"
#include "hardware_config.h"
#include "sd_layout.h"
#include <SPI.h>
#include <Wire.h>
#include <string.h>

SystemTFT tft;
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#include "status_led.h"
#include "clock_service.h"
#include "lid_oled_raster.h"
S3OLED display;
static bool tftReady = false;
#else
static SPIClass sdSPI(HSPI);
static TwoWire oledWire(1);
Adafruit_SSD1306 display(128, 32, &oledWire, -1, 400000, 100000);
#endif
bool sdCardOK = false;
bool oledOK = false;
uint8_t oledAddress = 0;

namespace {
#if CONFIG_IDF_TARGET_ESP32S3
bool lidOLED=false,presentingLid=false,haveSavedOLED=false,lidWriteFailed=false;
uint8_t savedOLED[512];
bool softwarePanelAsleep=false;
uint32_t lidAt=0,lidPower=UINT32_MAX;uint64_t lidSecond=UINT64_MAX;
bool offscreenOLEDApplication=false;bool tftEverReady=false;uint8_t panelPhase=0;uint32_t panelAt=0;
bool initOLED(){
    if(oledOK)return true;
    for(uint8_t address:{uint8_t(0x3C),uint8_t(0x3D)}){
        if(S3Board::oledProbe(address)&&display.begin(SSD1306_SWITCHCAPVCC,address,false,false)){
            oledAddress=address;oledOK=true;return true;
        }
    }
    return false;
}
                                                                                   
void servicePanelSleep(){
    if(!tftEverReady)return;
    const uint32_t now=millis();
    if(S3Board::screenOffByButton()){
        if(tftReady||panelPhase||S3Board::physicalDisplaySupplyEnabled()){
            tftReady=false;panelPhase=0;tft.cancelOverlay();
            S3Board::setTFTReset(false);
            pinMode(38,INPUT);pinMode(18,INPUT);S3Board::applyDisplayPower(false);
        }
        return;
    }
    if(tftReady)return;
    if(!panelPhase){
        S3Board::applyDisplayPower(true);
        digitalWrite(38,HIGH);pinMode(38,OUTPUT);digitalWrite(18,LOW);pinMode(18,OUTPUT);
        S3Board::setTFTReset(false);panelPhase=1;panelAt=now;return;
    }
    const uint32_t elapsed=now-panelAt;
    if(panelPhase==1){if(elapsed<20)return;S3Board::setTFTReset(true);panelPhase=2;panelAt=now;return;}
    if(panelPhase==2){if(elapsed<150)return;tft.writecommand(0x11);panelPhase=3;panelAt=now;return;}
    if(panelPhase==3){
        if(elapsed<120)return;
                                                                     
        auto command=[](uint8_t c,const uint8_t* bytes,unsigned n){tft.writecommand(c);for(unsigned i=0;i<n;++i)tft.writedata(bytes[i]);};
        const uint8_t normal[]={0},b6[]={0x0a,0x82},ram[]={0,0xe0},col[]={0x55},por[]={0x0c,0x0c,0,0x33,0x33},gctrl[]={0x35},vcom[]={0x28},lcm[]={0x0c},en[]={1,0xff},vrh[]={0x10},vdv[]={0x20},fr[]={0x0f},power[]={0xa4,0xa1};
        const uint8_t gp[]={0xd0,0,2,7,0x0a,0x28,0x32,0x44,0x42,6,0x0e,0x12,0x14,0x17},gn[]={0xd0,0,2,7,0x0a,0x28,0x31,0x54,0x47,0x0e,0x1c,0x17,0x1b,0x1e};
        command(0x13,normal,0);command(0xb6,b6,2);command(0xb0,ram,2);command(0x3a,col,1);command(0xb2,por,5);
        command(0xb7,gctrl,1);command(0xbb,vcom,1);command(0xc0,lcm,1);command(0xc2,en,2);command(0xc3,vrh,1);command(0xc4,vdv,1);command(0xc6,fr,1);command(0xd0,power,2);command(0xe0,gp,14);command(0xe1,gn,14);
                                                                           
                                                                              
                                                                                
#if defined(TFT_INVERSION_OFF)
        tft.writecommand(0x20);                                               
#else
        tft.writecommand(0x21);                                            
#endif
        tft.setRotation(3);panelPhase=4;panelAt=now;return;
    }
    if(panelPhase==4){if(elapsed<10)return;tft.resetViewport();tft.fillScreen(TFT_BLACK);tft.writecommand(0x29);panelPhase=5;panelAt=now;return;}
    if(panelPhase==5&&elapsed>=120){panelPhase=0;tftReady=true;SystemUI::invalidate();}
}
#endif
void ensureSDFolders() {
    for (const char* path : SDLayout::DIRECTORIES) {
        if (SD.exists(path)) {
                                                                            
            File entry = SD.open(path, FILE_READ);
            if (!entry) Serial.printf("SD: cannot check %s; left unchanged\n", path);
            else if (!entry.isDirectory())
                Serial.printf("SD: %s is a file, not a folder; left unchanged\n", path);
            entry.close();
            continue;
        }
                                                                                 
        const char* slash = strrchr(path, '/');
        if (slash != path) {
            char parent[32];
            const size_t length = size_t(slash - path);
            if (length >= sizeof(parent)) continue;
            memcpy(parent, path, length); parent[length] = 0;
            File entry = SD.open(parent, FILE_READ);
            const bool usable = entry && entry.isDirectory();
            entry.close();
            if (!usable) {
                Serial.printf("SD: cannot check parent %s for %s; left unchanged\n", parent, path);
                continue;
            }
        }
                                                                             
        if (SD.mkdir(path)) Serial.printf("SD: created %s\n", path);
        else Serial.printf("SD: cannot create %s; check card space/access\n", path);
    }
}
}

bool displaysReady() {
#if CONFIG_IDF_TARGET_ESP32S3
    return tftReady && S3Board::displaySupplyEnabled();
#else
    return true;
#endif
}

void initDisplays() {
#if CONFIG_IDF_TARGET_ESP32S3
    ClockService::begin();
    if (!S3Board::begin()) return;
                                                                         
    pollLidOLED();
    if(tftEverReady)return;
    tftReady = false;
    if (!S3Board::displaySupplyEnabled()) {
        Serial.println("Display supply is OFF via Hall sensor/U1; open the lid or check GPIO16.");
        pollLidOLED();
        return;
    }
    oledOK=false;oledAddress=0;
    S3Board::resetTFT();
#endif
                                                                        
    pinMode(Pins::SD_CS, OUTPUT);
    digitalWrite(Pins::SD_CS, HIGH);
                                                                          
    delay(250);
    tft.init();
                                                                         
                                                                         
#if CONFIG_IDF_TARGET_ESP32S3
                                                                         
                                                                   
    const bool dmaReady = false;
#else
    const bool dmaReady = tft.initDMA();
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    tft.setRotation(3);                                                        
#else
    tft.setRotation(1);
#endif
    tft.setTextFont(1);
    tft.setTextSize(1);
    tft.setTextWrap(false);
    setup_t actual;
    tft.getSetup(actual);
    Serial.printf("TFT: driver=0x%04X size=%dx%d SPI=%d MHz mode=%d DMA=%s\n",
                  actual.tft_driver, tft.width(), tft.height(),
                  actual.tft_spi_freq / 10, TFT_SPI_MODE, dmaReady ? "ready" : "off");
    Serial.printf("TFT pins: MOSI=%d SCLK=%d CS=%d DC=%d RST=%d\n",
                  actual.pin_tft_mosi, actual.pin_tft_clk, actual.pin_tft_cs,
                  actual.pin_tft_dc, actual.pin_tft_rst);
    tft.fillScreen(TFT_BLACK);

#if CONFIG_IDF_TARGET_ESP32S3
#ifndef STERN_GBA_MEMORY
    Serial.println(tft.beginShadow()?"System UI: full-screen background ready in PSRAM.":"System UI: background allocation unavailable; alpha effect skipped.");
#endif
    tftReady = true;tftEverReady=true;
    SystemUI::begin();
#else
    oledWire.begin(Pins::OLED_SDA, Pins::OLED_SCL, Pins::I2C_HZ);
    oledWire.setTimeOut(30);
#endif
#if CONFIG_IDF_TARGET_ESP32S3 && defined(STERN_GBA_MEMORY)
                                                                             
                                                                  
    const uint8_t off[] = {0xAE, 0x8D, 0x10};
    for (uint8_t address : {0x3C, 0x3D})
        if (S3Board::oledProbe(address)) S3Board::oledWrite(address, 0, off, sizeof(off));
    return;
#endif
    const uint8_t addresses[] = {0x3C, 0x3D};
    for (uint8_t address : addresses) {
#if CONFIG_IDF_TARGET_ESP32S3
        if (!S3Board::oledProbe(address)) continue;
#else
        oledWire.beginTransmission(address);
        if (oledWire.endTransmission() != 0) continue;
#endif
        if (!display.begin(SSD1306_SWITCHCAPVCC, address, false, false)) continue;
        oledAddress = address;
        oledOK = true;
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setTextWrap(false);
        display.setCursor(0, 0);
        display.println("STERN OS / SHELL");
        display.println("Starting...");
        presentOLED(true);                                                               
        break;
    }
}

bool mountSD(bool createFolders) {
    if (sdCardOK) SD.end();
#if CONFIG_IDF_TARGET_ESP32S3
    if (!S3Board::ready() || !tftEverReady) { sdCardOK = false; StatusLED::sdMountResult(false); return false; }
    SPIClass& sdSPI = tft.getSPIinstance();
#endif
    sdSPI.begin(Pins::SD_SCK, Pins::SD_MISO, Pins::SD_MOSI, Pins::SD_CS);
    uint32_t sdHz=Pins::SD_HZ;
    sdCardOK = SD.begin(Pins::SD_CS, sdSPI, sdHz);
#if CONFIG_IDF_TARGET_ESP32S3
    if(!sdCardOK){SD.end();Serial.println("SD:20MHz init failed; retrying4MHz");sdHz=4000000;sdCardOK=SD.begin(Pins::SD_CS,sdSPI,4000000);}
#endif
    if (sdCardOK && SD.cardType() == CARD_NONE) {
        SD.end();
        sdCardOK = false;
    }
    Serial.printf("SD: %s, SCK%d MISO%d MOSI%d CS%d, %lu Hz\n",
                  sdCardOK ? "OK" : "not mounted", Pins::SD_SCK, Pins::SD_MISO,
                  Pins::SD_MOSI, Pins::SD_CS, (unsigned long)sdHz);
#if CONFIG_IDF_TARGET_ESP32S3
    StatusLED::sdMountResult(sdCardOK);
#endif
    if (sdCardOK && createFolders) ensureSDFolders();
    return sdCardOK;
}

                                                                              
                                                                               
bool presentOLED(bool force) {
    if(!oledOK)return false;
#if CONFIG_IDF_TARGET_ESP32S3
    if(!presentingLid&&!offscreenOLEDApplication&&!S3Board::displaySupplyEnabled()){
        if(lidOLED){memcpy(savedOLED,display.getBuffer(),sizeof(savedOLED));haveSavedOLED=true;lidSecond=UINT64_MAX;}
        pollLidOLED();return lidOLED;
    }
#endif
    static uint8_t shadow[512];static bool valid=false;
    uint8_t* pixels=display.getBuffer();if(!pixels)return false;
#if !CONFIG_IDF_TARGET_ESP32S3
    oledWire.setClock(400000);
#endif
    bool ok=true;
    for(int page=0;page<4&&ok;++page) {
        int first=0,last=127;
        if(valid&&!force){while(first<128&&pixels[page*128+first]==shadow[page*128+first])++first;
            while(last>=first&&pixels[page*128+last]==shadow[page*128+last])--last;}
        if(first>last)continue;
        const uint8_t command[]={0x00,0x22,uint8_t(page),uint8_t(page),0x21,uint8_t(first),uint8_t(last)};
#if CONFIG_IDF_TARGET_ESP32S3
        ok = S3Board::oledWrite(oledAddress, 0, command + 1, sizeof(command) - 1);
        if (ok) ok = S3Board::oledWrite(oledAddress, 0x40, pixels+page*128+first, last-first+1);
#else
        oledWire.beginTransmission(oledAddress);oledWire.write(command,sizeof(command));
        ok=oledWire.endTransmission()==0;
        for(int col=first;col<=last&&ok;col+=32){int n=min(32,last-col+1);oledWire.beginTransmission(oledAddress);
            oledWire.write(uint8_t(0x40));oledWire.write(pixels+page*128+col,n);ok=oledWire.endTransmission()==0;}
#endif
        if(ok)memcpy(shadow+page*128+first,pixels+page*128+first,last-first+1);
    }
#if !CONFIG_IDF_TARGET_ESP32S3
    oledWire.setClock(100000);
#endif
    valid=ok;return ok;
}

void setOffscreenOLEDApplication(bool enabled){
#if CONFIG_IDF_TARGET_ESP32S3
 offscreenOLEDApplication=enabled;
#else
 (void)enabled;
#endif
}
void pollLidOLED(){
#if CONFIG_IDF_TARGET_ESP32S3
    if(!S3Board::ready())return;
    servicePanelSleep();
    if(offscreenOLEDApplication)return;
    if(S3Board::displaySupplyEnabled()){
        if(!lidOLED)return;lidOLED=false;
        if(oledOK){
#ifdef STERN_GBA_MEMORY
            const uint8_t off[]={0xAE,0x8D,0x10};S3Board::oledWrite(oledAddress,0,off,sizeof(off));
#else
            if(haveSavedOLED)memcpy(display.getBuffer(),savedOLED,sizeof(savedOLED));else display.clearDisplay();
            presentingLid=true;presentOLED(true);presentingLid=false;
#endif
        }
        haveSavedOLED=false;return;
    }
    const uint32_t now=millis();
    if(lidOLED&&lidWriteFailed&&uint32_t(now-lidAt)<250)return;
    if(!lidOLED&&uint32_t(now-lidAt)<250)return;                               
    if(!lidOLED){
        lidAt=now;haveSavedOLED=oledOK&&display.getBuffer();
        if(haveSavedOLED)memcpy(savedOLED,display.getBuffer(),sizeof(savedOLED));
        if(!initOLED())return;
                                                                
        const uint8_t on[]={0x8D,0x14,0xAF};if(!S3Board::oledWrite(oledAddress,0,on,sizeof(on)))return;
        lidOLED=true;lidWriteFailed=false;lidSecond=UINT64_MAX;lidPower=UINT32_MAX;
    }
    const uint64_t second=ClockService::nowMillis()/1000;const auto& p=S3Board::power();
    if(second==lidSecond&&p.revision==lidPower)return;
    char clock[12],date[12];ClockService::text(clock,sizeof(clock));ClockService::date(date,sizeof(date));
    LidOLEDRaster::render(display.getBuffer(),clock,date,p.state==S3Board::BatteryState::Valid,p.percent);
    presentingLid=true;const bool ok=presentOLED(lidSecond==UINT64_MAX);presentingLid=false;
    lidWriteFailed=!ok;
    if(ok){lidSecond=second;lidPower=p.revision;}else lidAt=now;
#endif
}

#if CONFIG_IDF_TARGET_ESP32S3
S3OLED::S3OLED() : Adafruit_SSD1306(128, 32, &Wire, -1) {}
bool S3OLED::begin(uint8_t vcs, uint8_t address, bool reset, bool periphBegin) {
    (void)vcs; (void)reset; (void)periphBegin;
    if (!buffer) buffer = static_cast<uint8_t*>(calloc(128 * 4, 1));
    if (!buffer) return false;
    static const uint8_t commands[] = {
        0xAE, 0xD5, 0x80, 0xA8, 31, 0xD3, 0, 0x40, 0x8D, 0x14,
        0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x02, 0x81, 0x8F, 0xD9, 0xF1,
        0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF
    };
    return S3Board::oledWrite(address, 0, commands, sizeof(commands));
}
void S3OLED::display() { presentOLED(false); }
#endif
