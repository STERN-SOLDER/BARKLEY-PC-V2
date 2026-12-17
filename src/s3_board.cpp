#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#include "system_settings.h"
#include "battery_service.h"
#include "status_led.h"
#include "encoder_decoder.h"
#include <Preferences.h>
#include "hardware_config.h"
#include <SPI.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "haptic_envelope.h"
#include <Wire.h>
#include "power_i2c.h"
#include <string.h>

namespace S3Board {
namespace {
SPIClass controlSPI(FSPI);
constexpr uint8_t CS = 4, MOSI = 11, SCK = 12, MISO = 13;
constexpr uint8_t PERIPHERAL_EN = 5, CHARGE_INPUT_EN = 6, IP_KEY = 17, LID = 16;
constexpr uint8_t IODIRA = 0x00, IODIRB = 0x01, IOCON = 0x0A;
constexpr uint8_t GPPUA = 0x0C, GPPUB = 0x0D, GPIOA = 0x12, GPIOB = 0x13, OLATA = 0x14, OLATB = 0x15;
constexpr uint8_t SDA_MASK = 0x80, SCL_MASK = 0x40, TFT_RESET = 0x20;
uint8_t directionA = 0xCF;
uint8_t commandedLatchB = 0;
uint8_t commandedLatchA = 0;
char outputProblem[96]={};
bool initialized = false, started = false;
uint32_t lastEncoder = 0;
bool wakePending=false;uint8_t wakePhase=0;uint32_t wakeAt=0,lastWakeAttempt=0;bool wakeAttempted=false;
Haptic::Envelope haptic;esp_timer_handle_t hapticTimer=nullptr;
bool diagnosticMotor=false;
uint64_t diagnosticMotorUntil=0;
constexpr uint32_t DIAGNOSTIC_MOTOR_US=150000;
enum class HapticResult:uint8_t {None,Started,Disabled,NotReady,LidClosed,NoTimer,Active,Diagnostic,Cooldown,Power,Timer,Output};
struct HapticStatistics {uint32_t requests=0,started=0,completed=0,recovered=0,timerErrors=0,powerErrors=0,outputErrors=0;HapticResult last=HapticResult::None;} hapticStats;
struct BoostAttempt {uint8_t before=0,after=0,error=0;bool attempted=false,enabled=false,confirmed=false;} boostAttempt;
uint8_t fpcStable=15,fpcCandidate=15;uint32_t fpcChanged=0;
bool buttonScreenOff=false,screenButtonArmed=false;
SemaphoreHandle_t controlMutex=nullptr;
struct ControlGuard {bool held;explicit ControlGuard(TickType_t wait=portMAX_DELAY):held(controlMutex&&xSemaphoreTakeRecursive(controlMutex,wait)==pdTRUE){}~ControlGuard(){if(held)xSemaphoreGiveRecursive(controlMutex);} };

EncoderDecoder encoderDecoder;
EncoderFilter encoderFilter;
EncoderQueue encoderSteps;
esp_timer_handle_t encoderTimer=nullptr;
bool encoderBackground=false,encoderCapturing=false;
uint8_t encoderSavedMode=2,encoderActiveMode=2;
uint32_t encoderDropped=0,lastFpcPoll=0;
constexpr uint32_t ENCODER_PERIOD_US=250;
uint32_t encoderMaxGap = 0;
uint32_t encoderPlus = 0, encoderMinus = 0;
struct IPDiagnostic {
    bool ran = false, responding = false, keySent = false;
    uint8_t control = 0;
    uint8_t lastAddressError = 255;
} ipDiagnostic;
PowerStatus powerStatus, pendingPower;
uint8_t powerPhase = 0;
uint32_t lastPowerCycle = 0;
uint32_t lastPowerStep = 0;
bool powerStarted = false;

                                                                                 
                                                                          
bool probeIP(const char* phase, unsigned attempt) {
    Wire.beginTransmission(0x75);
    ipDiagnostic.lastAddressError = Wire.endTransmission(true);
    Serial.printf("IP5306 [%s %u]: addr=%u SDA=%d SCL=%d",
                  phase, attempt, ipDiagnostic.lastAddressError,
                  digitalRead(Pins::KEYPAD_SDA), digitalRead(Pins::KEYPAD_SCL));
    if (ipDiagnostic.lastAddressError != 0) { Serial.println(); return false; }
    uint8_t value=0;
    const uint8_t error=PowerI2C::read(0x75,0,&value,1);
    if(error){Serial.printf(" read_error=%u\n",error);return false;}
    ipDiagnostic.control=value;
    ipDiagnostic.responding = true;
    Serial.printf(" SYS_CTL0=0x%02X OK\n", ipDiagnostic.control);
    return true;
}

void diagnoseIP() {
    if (ipDiagnostic.ran) return;
    ipDiagnostic.ran = true;
    Serial.println("IP5306 diagnostic v2: address/read checks, optional single KEY pulse");
    delay(250);                                                                     
    bool onlyAddressNacks = true;
    for (unsigned attempt = 1; attempt <= 3; ++attempt) {
        if (probeIP("before KEY", attempt)) return;
        onlyAddressNacks &= ipDiagnostic.lastAddressError == 2;
        if (attempt != 3) delay(100);
    }
                                                                                 
    if (!onlyAddressNacks || !digitalRead(Pins::KEYPAD_SDA) || !digitalRead(Pins::KEYPAD_SCL)) {
        Serial.println("IP5306: KEY skipped; address ACK/read error or I2C bus problem");
        return;
    }
    if(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled()){Serial.println("IP5306: KEY wake skipped by saved5V OFF policy");return;}
    Serial.println("IP5306: one KEY pulse via GPIO17/Q2, 100 ms");
    ipDiagnostic.keySent = true;
    digitalWrite(IP_KEY, HIGH);                                     
    delay(100);
    digitalWrite(IP_KEY, LOW);                                                      
    delay(200);
    for (unsigned attempt = 1; attempt <= 5; ++attempt) {
        if (probeIP("after KEY", attempt)) return;
        if (attempt != 5) delay(150);
    }
    Serial.println("IP5306: no valid register read after wake attempt; check VIN/BAT and wiring");
}

void writeRegister(uint8_t reg, uint8_t value) {
    ControlGuard lock;
    if (reg == OLATA) commandedLatchA = value;
    if (reg == OLATB) commandedLatchB = value;
    controlSPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
    digitalWrite(CS, LOW);
    controlSPI.transfer(0x40); controlSPI.transfer(reg); controlSPI.transfer(value);
    digitalWrite(CS, HIGH); controlSPI.endTransaction();
}
uint8_t readRegister(uint8_t reg) {
    ControlGuard lock;
    controlSPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
    digitalWrite(CS, LOW);
    controlSPI.transfer(0x41); controlSPI.transfer(reg);
    const uint8_t result = controlSPI.transfer(0xFF);
    digitalWrite(CS, HIGH); controlSPI.endTransaction();
    return result;
}
void sampleEncoderLocked(){
    const uint32_t now=micros(),gap=now-lastEncoder;
    if(gap<(encoderBackground?100u:ENCODER_PERIOD_US))return;
    lastEncoder=now;
    if(gap>encoderMaxGap)encoderMaxGap=gap;
    const uint8_t ab=(readRegister(GPIOB)>>6)&3;
    if(!encoderFilter.sample(ab))return;
    const int step=encoderDecoder.sample(encoderFilter.state());
    if(step>0)++encoderPlus;
    if(step<0)++encoderMinus;
    if(step&&!encoderCapturing&&!encoderSteps.push(step))++encoderDropped;
}
void encoderTick(void*){
    ControlGuard lock(0);
    if(lock.held)sampleEncoderLocked();
}
void startEncoder(){
    Preferences p;
    if(p.begin("bpc-encoder",true)){
        const auto stored=p.getUChar("edges",2);p.end();
        if(EncoderDecoder::validMode(stored))encoderSavedMode=stored;
    }
    encoderActiveMode=encoderSavedMode;
    const uint8_t ab=(readRegister(GPIOB)>>6)&3;
    encoderDecoder.reset(ab);encoderDecoder.mode(encoderSavedMode);encoderFilter.reset(ab);
    encoderSteps.clear();encoderMaxGap=0;lastEncoder=micros();
    if(!controlMutex)return;
    esp_timer_create_args_t args{};args.callback=encoderTick;args.name="stern-encoder";
    args.dispatch_method=ESP_TIMER_TASK;args.skip_unhandled_events=true;
    if(esp_timer_create(&args,&encoderTimer)==ESP_OK)
        encoderBackground=esp_timer_start_periodic(encoderTimer,ENCODER_PERIOD_US)==ESP_OK;
    Serial.printf("Encoder: %s, %u edges/step\n",encoderBackground?"background 4 kHz":"cooperative fallback",encoderSavedMode);
}
void hapticTick(void*) {
    ControlGuard lock(0);if(!lock.held)return;
    if(diagnosticMotor){
        if(uint64_t(esp_timer_get_time())<diagnosticMotorUntil)return;
        diagnosticMotor=false;
    }
    if(!haptic.active){
        if(!diagnosticMotor&&(commandedLatchB&0x20))writeRegister(OLATB,commandedLatchB&~0x20);
        if(hapticTimer)esp_timer_stop(hapticTimer);return;
    }
    const bool on=haptic.drive(uint64_t(esp_timer_get_time()));
    const uint8_t value=(commandedLatchB&~0x20)|(on?0x20:0);
    if(value!=commandedLatchB)writeRegister(OLATB,value);
    if(!haptic.active){++hapticStats.completed;if(hapticTimer)esp_timer_stop(hapticTimer);}
}
                                                                                  
                                                                                    
void recoverHaptic(uint64_t now){
    if(diagnosticMotor&&now>=diagnosticMotorUntil){
        diagnosticMotor=false;++hapticStats.recovered;
        if(hapticTimer)esp_timer_stop(hapticTimer);
    }
    if(haptic.active&&now-haptic.start>=Haptic::Envelope::duration(haptic.level)){
        ++hapticStats.recovered;
        haptic.cancel();if(hapticTimer)esp_timer_stop(hapticTimer);
    }
    if(!haptic.active&&!diagnosticMotor&&(commandedLatchB&0x20))writeRegister(OLATB,commandedLatchB&~0x20);
}
void beginHapticTimer(){
    if(!controlMutex)controlMutex=xSemaphoreCreateRecursiveMutex();
    if(!controlMutex||hapticTimer)return;
    esp_timer_create_args_t args{};args.callback=hapticTick;args.name="stern-haptic";
    args.dispatch_method=ESP_TIMER_TASK;args.skip_unhandled_events=true;
    if(esp_timer_create(&args,&hapticTimer)!=ESP_OK)hapticTimer=nullptr;
}
                                                                               
void release(uint8_t mask, bool high) {
    const uint8_t next = high ? (directionA | mask) : (directionA & ~mask);
    if (next != directionA) { directionA = next; writeRegister(IODIRA, next); }
}
bool clockHigh() {
    release(SCL_MASK, true);
    const uint32_t deadline = micros();
    do {
        if (readRegister(GPIOA) & SCL_MASK) return true;
        delayMicroseconds(1);
    } while (uint32_t(micros() - deadline) < 1000);
    return false;
}
void stop() {
    release(SDA_MASK, false);
    clockHigh();
    release(SDA_MASK, true);
}
bool start() {
    release(SDA_MASK, true);
    if (!clockHigh()) return false;
    if (!(readRegister(GPIOA) & SDA_MASK)) {
                                                                   
        for (unsigned i = 0; i < 9; ++i) {
            release(SCL_MASK, false);
            if (!clockHigh()) return false;
        }
        stop();
        if (!(readRegister(GPIOA) & SDA_MASK)) return false;
    }
    release(SDA_MASK, false); release(SCL_MASK, false);
    return true;
}
bool sendByte(uint8_t value) {
    for (uint8_t bit = 0x80; bit; bit >>= 1) {
        release(SDA_MASK, value & bit);
        if (!clockHigh()) return false;
        release(SCL_MASK, false);
    }
    release(SDA_MASK, true);
    if (!clockHigh()) return false;
    const bool ack = !(readRegister(GPIOA) & SDA_MASK);
    release(SCL_MASK, false);
    pollEncoder();                                                                  
    return ack;
}
uint8_t readI2C(uint8_t address, uint8_t reg, uint8_t* values, size_t size) {
    return PowerI2C::read(address,reg,values,size);
}
uint32_t lastChargeCheck=0,chargeRevision=UINT32_MAX,settingRevision=UINT32_MAX,cableRevision=0,checkedCableRevision=UINT32_MAX;
bool cable=false,cableKnown=false,cableCandidate=false;uint8_t cableVotes=0;uint32_t lastCable=0;
void pollCable(){
 uint32_t now=millis();if(uint32_t(now-lastCable)<150)return;lastCable=now;
 const uint32_t a=analogReadMilliVolts(7),b=analogReadMilliVolts(10);
 const bool on=a>180||b>180,off=a<100&&b<100;
 if(!on&&!off){cableVotes=0;return;}
 if(cableVotes==0||cableCandidate!=on){cableCandidate=on;cableVotes=1;return;}
 if(cableVotes<2)++cableVotes;
 if(cableVotes==2&&(!cableKnown||cable!=on)){cable=on;cableKnown=true;++cableRevision;}
}
void pollChargeControl(){
 const uint32_t now=millis(),revision=SystemSettings::revision();
 if(chargeRevision==powerStatus.revision&&settingRevision==revision&&checkedCableRevision==cableRevision&&uint32_t(now-lastChargeCheck)<2000)return;
 const bool cableChanged=checkedCableRevision!=cableRevision;
 lastChargeCheck=now;chargeRevision=powerStatus.revision;settingRevision=revision;checkedCableRevision=cableRevision;
 const auto previous=BatteryService::control();BatteryService::Sample sample;
 sample.valid=powerStatus.state==BatteryState::Valid;sample.soc=powerStatus.socQ8;sample.millivolts=powerStatus.millivolts;sample.cableKnown=cableKnown;sample.cable=cable;
 if(cableChanged&&cableKnown)BatteryService::readAndUpdate(cableKnown,cable);else BatteryService::update(sample);const auto& control=BatteryService::control();
 if(previous.limit80!=control.limit80||previous.held!=control.held||previous.confirmed!=control.confirmed||previous.reconnect!=control.reconnect)
  Serial.printf("Charge policy: limit=%s; request=%s; latch=%s; reconnect=%s; I2C error=%u\r\n",control.limit80?"selected SOC ceiling":"normal full",control.held?"OFF":"ON",control.confirmed?"confirmed":"NOT confirmed",control.reconnect?"required":"no",control.error);
}
void pollPower() {
    const uint32_t now = millis();
    if (powerPhase == 0) {
        if (uint32_t(now - lastPowerCycle) < (powerStarted ? 2000u : 1000u)) return;
        lastPowerCycle = now;
        powerStarted = true;
        pendingPower = PowerStatus{};
        powerPhase = 1;
    }
    if (powerPhase != 1 && uint32_t(now - lastPowerStep) < 10) return;
    lastPowerStep = now;
    uint8_t data[2] = {};
                                                                    
                                                                             
    switch (powerPhase) {
    case 1:
        pendingPower.gaugeError = readI2C(0x36, 0x02, data, 2);
        if (pendingPower.gaugeError) {
            pendingPower.state = pendingPower.gaugeError == 2 ? BatteryState::GaugeUnavailable : BatteryState::ReadError;
            powerPhase = 3;
        } else {
            pendingPower.millivolts = (uint32_t(uint16_t(data[0]) << 8 | data[1]) * 5) / 64;
            if (pendingPower.millivolts < 2500 || pendingPower.millivolts > 4500) {
                pendingPower.state = BatteryState::InvalidVoltage;
                powerPhase = 3;
            } else powerPhase = 2;
        }
        break;
    case 2:
        pendingPower.gaugeError = readI2C(0x36, 0x04, data, 2);
        if (pendingPower.gaugeError || (data[0] == 255 && data[1] == 255)) {
            if (!pendingPower.gaugeError) pendingPower.gaugeError = 254;
            pendingPower.state = BatteryState::ReadError;
        } else {
            pendingPower.socQ8 = min(uint16_t(25600),uint16_t(uint16_t(data[0])<<8|data[1]));
            pendingPower.percent = pendingPower.socQ8/256;
            pendingPower.state = BatteryState::Valid;
        }
        powerPhase = 3;
        break;
    case 3:
        pendingPower.chargerError = readI2C(0x75, 0x70, data, 1);
        if (!pendingPower.chargerError) {
            pendingPower.charging = (data[0] & 0x08) != 0;
            powerPhase = 4;
            break;
        }
        powerPhase = 5;
        break;
    case 4:
        pendingPower.chargerError = readI2C(0x75, 0x71, data, 1);
        pendingPower.chargerValid = pendingPower.chargerError == 0;
        pendingPower.full = pendingPower.chargerValid && (data[0] & 0x08);
        powerPhase = 5;
        break;
    }
    if(powerPhase==5){powerPhase=6;return;}
    if(powerPhase==6){
        const uint8_t rateError=readI2C(0x36,0x16,data,2);
        pendingPower.rateValid=!rateError&&pendingPower.state==BatteryState::Valid;
        pendingPower.rateRaw=int16_t(uint16_t(data[0])<<8|data[1]);
        pendingPower.revision = powerStatus.revision + 1;
        powerStatus = pendingPower;                                                         
        powerPhase = 0;
        if (powerStatus.revision == 1) {
            Serial.printf("Battery first sample: %s; %u mV; gauge error=%u; charger error=%u\n",
                          batteryStateText(), powerStatus.millivolts, powerStatus.gaugeError, powerStatus.chargerError);
            if (powerStatus.state == BatteryState::Valid)
                Serial.printf("Battery estimated SOC: %u%%; %s\n", powerStatus.percent, chargeStateText());
        }
    }
}
}

bool begin() {
    SystemSettings::begin();
    if (started) return initialized;
    started = true;
                                                                                    
    digitalWrite(IP_KEY, LOW); pinMode(IP_KEY, OUTPUT);
    digitalWrite(CHARGE_INPUT_EN, HIGH); pinMode(CHARGE_INPUT_EN, OUTPUT);
    digitalWrite(PERIPHERAL_EN, HIGH); pinMode(PERIPHERAL_EN, OUTPUT);
                                                                          
                                                                          
    digitalWrite(LID,HIGH);pinMode(LID,OUTPUT);
    delay(20);
    StatusLED::begin();
    Wire.begin(Pins::KEYPAD_SDA, Pins::KEYPAD_SCL, Pins::I2C_HZ);
    Wire.setTimeOut(30);
    BatteryService::readAndUpdate(false,false);                                                      
    digitalWrite(CS, HIGH); pinMode(CS, OUTPUT);
    controlSPI.begin(SCK, MISO, MOSI, CS);
    beginHapticTimer();
    writeRegister(IOCON, 0x08);                                                            
    if (readRegister(IOCON) != 0x08) {
        Serial.println("MCP23S17: not detected; TFT reset and OLED unavailable");
        diagnoseIP();                                                           
        BatteryService::readAndUpdate(false,false);
        return false;
    }
                                                                                   
                                                                                   
    writeRegister(OLATA, TFT_RESET);
    writeRegister(OLATB, 0x00);
    writeRegister(GPPUA, 0xCF);
    writeRegister(GPPUB, 0xCF);
                                                                              
    for(unsigned attempt=0;attempt<3;++attempt){
        writeRegister(IODIRA, directionA);
        writeRegister(IODIRB, 0xCF);
        if(readRegister(IODIRA)==directionA&&readRegister(IODIRB)==0xCF)break;
        delay(2);
    }
    initialized = true;
    const uint8_t inputs=readRegister(GPIOB);
    encoderDecoder.reset((inputs >> 6) & 3);encoderFilter.reset((inputs >> 6)&3);
    fpcStable=fpcCandidate=inputs&15;fpcChanged=millis();
    lastEncoder=micros();
    diagnoseIP();
    BatteryService::readAndUpdate(false,false);                                    
    const bool boostOK=setBoostAwake(!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled());
    Serial.println(boostOK?((SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())?"IP5306: 5V boost OFF command confirmed (USB may still supply VOUT).":"IP5306: 5V boost keep-alive confirmed for awake peripherals."):"IP5306: boost setting unconfirmed; check rail if a peripheral loses power.");
    report();
    startEncoder();
    return true;
}
bool setBoostAwake(bool enabled){
    if(!started||(enabled&&(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())))return false;
    boostAttempt=BoostAttempt{};boostAttempt.attempted=true;boostAttempt.enabled=enabled;
    if(!enabled){wakePending=false;if(wakePhase){digitalWrite(IP_KEY,LOW);wakePhase=0;}}
    uint8_t old=0;uint8_t error=readI2C(0x75,0,&old,1);
    boostAttempt.before=old;boostAttempt.error=error;
    if(error){
     if(enabled&&error==2&&!wakePhase&&(!wakeAttempted||uint32_t(millis()-lastWakeAttempt)>=5000)&&digitalRead(Pins::KEYPAD_SDA)&&digitalRead(Pins::KEYPAD_SCL)){
      wakeAttempted=wakePending=true;lastWakeAttempt=wakeAt=millis();wakePhase=1;digitalWrite(IP_KEY,HIGH);
     }
     return false;
    }
    const uint8_t wanted=enabled?uint8_t(old|0x22):uint8_t(old&~0x22);
    if(wanted!=old){Wire.beginTransmission(0x75);Wire.write(uint8_t(0));Wire.write(wanted);boostAttempt.error=Wire.endTransmission(true);if(boostAttempt.error)return false;}
    uint8_t after=0;boostAttempt.error=readI2C(0x75,0,&after,1);boostAttempt.after=after;
                                                                                  
                                                                            
    boostAttempt.confirmed=!boostAttempt.error&&(after&0x22)==(wanted&0x22);
    if(!boostAttempt.error&&!boostAttempt.confirmed)boostAttempt.error=253;
    return boostAttempt.confirmed;
}
bool ready() { return initialized; }
bool physicalDisplaySupplyEnabled() { return started&&digitalRead(LID)!=LOW; }
void setScreenEnabled(bool enabled){buttonScreenOff=!enabled;}
void applyDisplayPower(bool enabled){if(started)digitalWrite(LID,enabled?HIGH:LOW);}
void setTFTReset(bool released){if(!initialized)return;ControlGuard lock;writeRegister(OLATA,(commandedLatchA&~TFT_RESET)|(released?TFT_RESET:0));}
bool screenOffByButton() { return buttonScreenOff; }
void armScreenButton() { screenButtonArmed=true; }
bool displaySupplyEnabled() { return physicalDisplaySupplyEnabled()&&!buttonScreenOff; }
void resetTFT() {
    if (!initialized) return;
    const uint8_t held = commandedLatchA;
    writeRegister(OLATA, held & ~TFT_RESET); delay(20);
    writeRegister(OLATA, held | TFT_RESET); delay(120);
}
bool oledProbe(uint8_t address) {
    if (!initialized) return false;                                                     
    const bool ok = start() && sendByte(address << 1);
    stop(); return ok;
}
bool oledWrite(uint8_t address, uint8_t control, const uint8_t* data, size_t size) {
    if (!initialized) return false;
    bool ok = start() && sendByte(address << 1) && sendByte(control);
    for (size_t i = 0; i < size && ok; ++i) ok = sendByte(data[i]);
    stop(); return ok;
}
bool readFPC(uint8_t& bits){if(!initialized)return false;bits=(readRegister(GPIOB)&15)|8;return true;}
bool inspectMCP(MCPState& state) {
    if (!initialized) return false;
    state.iocon = readRegister(IOCON);
    if (state.iocon != 0x08) return false;
    state.directionA = readRegister(IODIRA); state.directionB = readRegister(IODIRB);
    state.latchA = readRegister(OLATA); state.latchB = readRegister(OLATB);
    state.pinsA = readRegister(GPIOA); state.pinsB = readRegister(GPIOB);
    const auto stats=encoderStatus();
    state.encoderPlus=stats.stepsPlus;state.encoderMinus=stats.stepsMinus;
    state.encoderInvalid=stats.invalid;state.encoderMaxGapMicros=stats.maxGap;
    return true;
}
uint8_t diagnosticRead(uint8_t address, uint8_t reg, uint8_t* data, size_t size) {
    const bool ip = address == 0x75 && size == 1 &&
        (reg <= 2 || (reg >= 0x20 && reg <= 0x24) || (reg >= 0x70 && reg <= 0x72));
    const bool gauge = address == 0x36 && size == 2 &&
        (reg == 2 || reg == 4 || reg == 6 || reg == 8 || reg == 0x0C || reg == 0x1A);
    const bool keyboard = (address == 0x34 || address == 0x35) && size == 1 &&
        (reg == 1 || reg == 2 || reg == 3 || (reg >= 0x14 && reg <= 0x16) ||
         (reg >= 0x1D && reg <= 0x1F) || (reg >= 0x23 && reg <= 0x25) || (reg >= 0x2C && reg <= 0x2E));
    if (!started || !data || !(ip || gauge || keyboard)) return 253;
    return readI2C(address, reg, data, size);
}
static bool diagnosticOutput(uint8_t mask, bool enabled) {
    ControlGuard lock;
    if (!initialized) {snprintf(outputProblem,sizeof(outputProblem),"MCP not initialized");return false;}
    if (!enabled) {
                                                                               
                                                                   
        writeRegister(OLATB, commandedLatchB & ~mask);
        for(unsigned attempt=0;attempt<3;++attempt){
            const uint8_t cfg=readRegister(IOCON),latch=readRegister(OLATB);
            if(cfg==0x08&&!(latch&mask)){outputProblem[0]=0;return true;}
            snprintf(outputProblem,sizeof(outputProblem),"MCP OFF cfg=%02X latch=%02X mask=%02X",cfg,latch,mask);
            writeRegister(OLATB,commandedLatchB&~mask);
        }
        return false;
    }
    for(unsigned attempt=0;attempt<3;++attempt){
        const uint8_t cfg=readRegister(IOCON),dir=readRegister(IODIRB);
        if(cfg!=0x08){snprintf(outputProblem,sizeof(outputProblem),"MCP cfg=%02X expected08",cfg);continue;}
                                                                            
        if(dir&mask){
            writeRegister(OLATB,commandedLatchB&~mask);
            writeRegister(IODIRB,dir&uint8_t(~mask));
            if(readRegister(IODIRB)&mask){snprintf(outputProblem,sizeof(outputProblem),"MCP DIRB=%02X mask=%02X still INPUT",readRegister(IODIRB),mask);continue;}
        }
        writeRegister(OLATB,commandedLatchB|mask);
        const uint8_t latch=readRegister(OLATB);
        if(readRegister(IOCON)==0x08&&(latch&mask)==mask){outputProblem[0]=0;return true;}
        snprintf(outputProblem,sizeof(outputProblem),"MCP ON latch=%02X expectedmask=%02X",latch,mask);
    }
    writeRegister(OLATB,commandedLatchB&~mask);
    return false;
}
bool diagnosticAmp(bool enabled) {
    if(enabled&&(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())){snprintf(outputProblem,sizeof(outputProblem),"Energy saving or5V peripherals OFF");return false;}
                                                                            
                                                                                   

    return diagnosticOutput(0x10, enabled);
}
const char* outputError(){return outputProblem;}
bool amplifierEnabled(){return initialized&&(commandedLatchB&0x10)!=0;}
bool diagnosticVibration(bool enabled) {
    if(enabled&&!SystemSettings::hapticsEnabled())return false;
    if(enabled&&!hapticTimer)beginHapticTimer();
    ControlGuard lock;
    diagnosticMotor=false;
    cancelMenuHaptic();
                                                                                
                                                                               
    if(enabled){
        if(!hapticTimer||esp_timer_start_periodic(hapticTimer,1000)!=ESP_OK)return false;
        diagnosticMotorUntil=uint64_t(esp_timer_get_time())+DIAGNOSTIC_MOTOR_US;
    }
    const bool ok=diagnosticOutput(0x20,enabled);
    diagnosticMotor=enabled&&ok;
    if(enabled&&!ok){diagnosticOutput(0x20,false);esp_timer_stop(hapticTimer);}
    return ok;
}
void cancelMenuHaptic(){
    ControlGuard lock;
    haptic.cancel();if(hapticTimer)esp_timer_stop(hapticTimer);
    if(initialized&&!diagnosticMotor&&(commandedLatchB&0x20))writeRegister(OLATB,commandedLatchB&~0x20);
}
void menuHaptic(){
    ++hapticStats.requests;
    if(!SystemSettings::hapticsEnabled()){hapticStats.last=HapticResult::Disabled;return;}
    if(!initialized){hapticStats.last=HapticResult::NotReady;return;}
    if(!hapticTimer)beginHapticTimer();
    if(!hapticTimer){hapticStats.last=HapticResult::NoTimer;return;}
    {ControlGuard lock;const auto now=uint64_t(esp_timer_get_time());recoverHaptic(now);
     if(haptic.active){hapticStats.last=HapticResult::Active;return;}
     if(diagnosticMotor){hapticStats.last=HapticResult::Diagnostic;return;}
     if(haptic.used&&now-haptic.last<Haptic::Envelope::COOLDOWN_US){hapticStats.last=HapticResult::Cooldown;return;}}
                                                                                
                                                                            

                                                                               
    {ControlGuard lock;const uint8_t cfg=readRegister(IOCON),dir=readRegister(IODIRB);
     if(cfg!=0x08){hapticStats.last=HapticResult::Output;++hapticStats.outputErrors;return;}
     if(dir&0x20){writeRegister(OLATB,commandedLatchB&~0x20);writeRegister(IODIRB,dir&~0x20);if(readRegister(IODIRB)&0x20){hapticStats.last=HapticResult::Output;++hapticStats.outputErrors;return;}}}
    if(!SystemSettings::hapticsEnabled()){hapticStats.last=HapticResult::Disabled;return;}
    ControlGuard lock;
    recoverHaptic(uint64_t(esp_timer_get_time()));
    if(diagnosticMotor){hapticStats.last=HapticResult::Diagnostic;return;}
    if(!haptic.request(uint64_t(esp_timer_get_time()),SystemSettings::hapticLevel()))return;
                                                                              
    esp_timer_stop(hapticTimer);                                                   
    if(esp_timer_start_periodic(hapticTimer,1000)!=ESP_OK){haptic.cancel();hapticStats.last=HapticResult::Timer;++hapticStats.timerErrors;return;}
    writeRegister(OLATB,commandedLatchB|0x20);
    hapticStats.last=HapticResult::Started;++hapticStats.started;
}
void buttonHaptic(){if(!encoderCapturing&&SystemSettings::buttonHapticsEnabled())menuHaptic();}
bool hapticCommand(const char* command){
    if(!command)return false;
    const bool status=!strcmp(command,"haptic status"),test=!strcmp(command,"haptic test"),reset=!strcmp(command,"haptic reset");
    if(!status&&!test&&!reset)return false;
    if(reset){
        bool busy;
        {ControlGuard lock;busy=diagnosticMotor;if(!busy){cancelMenuHaptic();haptic=Haptic::Envelope{};}}
        if(busy){Serial.println("HAPTIC BUSY: diagnostic motor test owns the output; use diag stop.");return true;}
    }
    if(test)menuHaptic();
    HapticStatistics statistics;BoostAttempt power;bool active,owned,timer=false;uint8_t latch;
    {ControlGuard lock;statistics=hapticStats;power=boostAttempt;active=haptic.active;owned=diagnosticMotor;latch=commandedLatchB;
     timer=hapticTimer&&esp_timer_is_active(hapticTimer);}
    static const char* reasons[]={"NONE","STARTED","MASTER_OR_ENERGY_OFF","MCP_NOT_READY","LID_CLOSED","NO_TIMER","PULSE_ACTIVE","DIAGNOSTIC_OWNS_MOTOR","COOLDOWN","BOOST_UNCONFIRMED","TIMER_START_FAILED","MCP_OUTPUT_UNCONFIRMED"};
    Serial.printf("HAPTIC last=%s requests=%lu started=%lu completed=%lu recovered=%lu timer_errors=%lu power_errors=%lu output_errors=%lu\r\n",reasons[unsigned(statistics.last)],(unsigned long)statistics.requests,(unsigned long)statistics.started,(unsigned long)statistics.completed,(unsigned long)statistics.recovered,(unsigned long)statistics.timerErrors,(unsigned long)statistics.powerErrors,(unsigned long)statistics.outputErrors);
    const auto& config=SystemSettings::get();
    Serial.printf("HAPTIC master=%u buttons=%u energy=%u level=%u lid=%u screen=%u active=%u timer=%u diagnostic=%u command_GPB5=%u\r\n",config.haptics,config.buttonHaptics,config.energySaving,config.hapticLevel,physicalDisplaySupplyEnabled(),displaySupplyEnabled(),active,timer,owned,bool(latch&0x20));
    MCPState state;
    if(inspectMCP(state))Serial.printf("HAPTIC MCP IOCON=%02X DIRB=%02X OLATB=%02X GPIOB=%02X\r\n",state.iocon,state.directionB,state.latchB,state.pinsB);
    else Serial.println("HAPTIC MCP readback unavailable");
    uint8_t sys=0,load=0;const uint8_t sysError=readI2C(0x75,0,&sys,1),loadError=readI2C(0x75,0x72,&load,1);
    Serial.printf("HAPTIC IP5306 SYS0=%02X error=%u LOAD=%02X error=%u last_boost_before=%02X after=%02X error=%u requested=%u confirmed=%u\r\n",sys,sysError,load,loadError,power.before,power.after,power.error,power.enabled,power.confirmed);
    if(test)Serial.println("HAPTIC test requested one normal bounded pulse. Motor response requires observation.");
    if(reset)Serial.println("HAPTIC service state cleared; settings and power configuration retained.");
    return true;
}
bool diagnosticUSBHost(bool enabled) {
    if(enabled&&(SystemSettings::energySaving()||!setBoostAwake(true)))return false;
    if (!initialized) return false;
    MCPState state;
    if (enabled && (!inspectMCP(state) || state.directionA != 0xCF || state.directionB != 0xCF)) return false;
    const uint8_t wanted = enabled ? commandedLatchA | 0x10 : commandedLatchA & ~0x10;
    writeRegister(OLATA, wanted);
    return inspectMCP(state) && (state.latchA & 0x10) == (wanted & 0x10);
}
void report() {
    Serial.printf("S3 power: peripheral 3V3 ON; IP5306 VIN gate ON; U1 enable=%s; FPC4 screen=%s\n",
                  physicalDisplaySupplyEnabled() ? "HIGH" : "LOW",buttonScreenOff?"OFF":"ON");
    Serial.printf("MCP23S17: %s; USB HOST EN command %s; audio/vibration command=%u/%u\n",
                  initialized ? "OK" : "missing", commandedLatchA & 0x10 ? "ON" : "OFF",
                  bool(commandedLatchB & 0x10), bool(commandedLatchB & 0x20));
    if (ipDiagnostic.responding)
        Serial.printf("IP5306 startup: register read OK, SYS_CTL0=0x%02X; KEY sent=%s\n",
                      ipDiagnostic.control, ipDiagnostic.keySent ? "yes" : "no");
    else
        Serial.printf("IP5306 startup: no valid register read; last addr error=%u; KEY sent=%s\n",
                      ipDiagnostic.lastAddressError, ipDiagnostic.keySent ? "yes" : "no");
    Serial.printf("Battery monitor: %s; %u mV; SOC %s; gauge error=%u\n",
                  batteryStateText(), powerStatus.millivolts,
                  powerStatus.state == BatteryState::Valid ? "available" : "unavailable", powerStatus.gaugeError);
    if (powerStatus.state == BatteryState::Valid) Serial.printf("Battery estimated SOC: %u%%\n", powerStatus.percent);
    Serial.printf("IP5306 charge status: %s; read error=%u\n", chargeStateText(), powerStatus.chargerError);
}
const ChargeControl& chargeControl(){return BatteryService::control();}
bool usbCableKnown(){return cableKnown;}
bool usbCableDetected(){return cable;}
const PowerStatus& power() { return powerStatus; }
const char* batteryStateText() {
    switch (powerStatus.state) {
    case BatteryState::Checking: return "Checking battery...";
    case BatteryState::GaugeUnavailable: return "No battery / gauge unavailable";
    case BatteryState::ReadError: return "Battery sensor read error";
    case BatteryState::InvalidVoltage: return "No valid battery voltage";
    case BatteryState::Valid: return "Battery voltage detected";
    }
    return "Battery status unknown";
}
const char* chargeStateText() {
                                                                                 
    if (powerStatus.state != BatteryState::Valid) return "Unknown - no battery data";
    if (!powerStatus.chargerValid) return "Unknown - IP5306 unavailable";
    if (powerStatus.full) return "Full (IP5306)";
    if (powerStatus.charging) return "Charging (IP5306)";
    return "Not charging";                                                                  
}
bool batteryLow() {
    return powerStatus.state == BatteryState::Valid && (powerStatus.percent <= 15 || powerStatus.millivolts <= 3300);
}
bool batteryCritical() {
    return powerStatus.state == BatteryState::Valid && (powerStatus.percent <= 5 || powerStatus.millivolts <= 3100);
}
bool battery(uint16_t& millivolts, uint8_t& percent) {
    if (powerStatus.state != BatteryState::Valid) return false;
    millivolts = powerStatus.millivolts;
    percent = powerStatus.percent;
    return true;
}
void pollEncoder() {
    if(!initialized)return;
    if(!encoderBackground){ControlGuard lock;if(lock.held)sampleEncoderLocked();}
    const uint32_t now=micros();
    if(uint32_t(now-lastFpcPoll)<500u)return;
    lastFpcPoll=now;
    const uint8_t buttons=readRegister(GPIOB)&15;const uint32_t ms=millis();
    if(buttons!=fpcCandidate){fpcCandidate=buttons;fpcChanged=ms;}
    else if(buttons!=fpcStable&&uint32_t(ms-fpcChanged)>=12){
        const uint8_t down=fpcStable&uint8_t(~buttons);fpcStable=buttons;
        if(screenButtonArmed&&(down&8))setScreenEnabled(buttonScreenOff);
        if(down)buttonHaptic();
    }
}
void poll() {
    if (!started) return;
    {ControlGuard lock(0);if(lock.held)recoverHaptic(uint64_t(esp_timer_get_time()));}
                                                                                
    static uint32_t policyRevision=UINT32_MAX,lastPolicy=0;static bool policyOK=false;
    if(policyRevision!=SystemSettings::revision()||(!policyOK&&uint32_t(millis()-lastPolicy)>=2000)){
     policyRevision=SystemSettings::revision();lastPolicy=millis();policyOK=true;
     if(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled()){cancelMenuHaptic();bool amp=diagnosticAmp(false),motor=diagnosticVibration(false),host=diagnosticUSBHost(false),boost=setBoostAwake(false);policyOK=amp&&motor&&host&&boost;}
     else policyOK=setBoostAwake(true);
    }
                                                                               
    static uint32_t lastAwakeCheck=0;
    if(!SystemSettings::energySaving()&&SystemSettings::peripheral5VEnabled()&&uint32_t(millis()-lastAwakeCheck)>=2000){lastAwakeCheck=millis();setBoostAwake(true);}
    if(wakePhase&&(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())){digitalWrite(IP_KEY,LOW);wakePhase=0;wakePending=false;}
    if(wakePhase==1&&uint32_t(millis()-wakeAt)>=100){digitalWrite(IP_KEY,LOW);wakePhase=2;wakeAt=millis();}
    else if(wakePhase==2&&uint32_t(millis()-wakeAt)>=200){wakePhase=0;if(wakePending){wakePending=false;setBoostAwake(true);}}
    pollEncoder();pollPower();pollCable();pollChargeControl();StatusLED::poll();pollEncoder();
}
int encoderPending(){ControlGuard lock;return lock.held&&encoderSteps.pending();}
int takeEncoderStep(){ControlGuard lock;return lock.held?encoderSteps.pop():0;}
EncoderStatus encoderStatus(){
    ControlGuard lock;
    EncoderStatus r;
    if(!lock.held)return r;
    r.rawPlus=encoderDecoder.positiveEdges();r.rawMinus=encoderDecoder.negativeEdges();
    r.invalid=encoderDecoder.invalidTransitions();r.edgesA=encoderDecoder.aEdges();r.edgesB=encoderDecoder.bEdges();
    r.stepsPlus=encoderPlus;r.stepsMinus=encoderMinus;r.maxGap=encoderMaxGap;r.dropped=encoderDropped;
    r.ab=encoderFilter.state();r.mode=encoderActiveMode;r.background=encoderBackground;return r;
}
uint8_t encoderMode(){return encoderSavedMode;}
bool saveEncoderMode(uint8_t edges){
    if(!EncoderDecoder::validMode(edges)||!initialized)return false;
    if(edges!=encoderSavedMode){
        Preferences p;if(!p.begin("bpc-encoder",false))return false;
        const bool ok=p.putUChar("edges",edges)==1;p.end();if(!ok)return false;
    }
    ControlGuard lock;if(!lock.held)return false;
    encoderSavedMode=encoderActiveMode=edges;encoderDecoder.mode(edges);encoderSteps.clear();return true;
}
void encoderCapture(bool on){
    ControlGuard lock;if(!lock.held)return;
    encoderCapturing=on;encoderActiveMode=encoderSavedMode;
    encoderDecoder.mode(encoderSavedMode);encoderSteps.clear();encoderMaxGap=0;encoderDropped=0;
    if(on)cancelMenuHaptic();
}
void encoderTrialMode(uint8_t edges){
    ControlGuard lock;if(!lock.held||!encoderCapturing||!EncoderDecoder::validMode(edges))return;
    encoderActiveMode=edges;encoderDecoder.mode(edges);encoderSteps.clear();
}
}
#endif
