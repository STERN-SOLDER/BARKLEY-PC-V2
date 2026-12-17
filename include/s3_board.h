#pragma once
#include <Arduino.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "battery_service.h"
namespace S3Board {
                                                                 
                                                                        
bool begin();
bool ready();
bool displaySupplyEnabled();
bool physicalDisplaySupplyEnabled();                                                         
void setScreenEnabled(bool enabled);                                                   
void applyDisplayPower(bool enabled);
void setTFTReset(bool released);
bool screenOffByButton();                                        
void armScreenButton();                                                 
void resetTFT();
void poll();
void pollEncoder();                                                                              
void report();
enum class BatteryState : uint8_t { Checking, GaugeUnavailable, ReadError, InvalidVoltage, Valid };
struct PowerStatus {
    BatteryState state = BatteryState::Checking;
    uint16_t millivolts = 0, socQ8 = 0;
    uint8_t percent = 0;
    int16_t rateRaw=0;bool rateValid=false;                                     
                                                                      
    uint8_t gaugeError = 0, chargerError = 0;
    bool chargerValid = false, charging = false, full = false;
    uint32_t revision = 0;
};
                                                                                     
const PowerStatus& power();
using ChargeControl = BatteryService::Control;
const ChargeControl& chargeControl();
bool usbCableKnown();
bool usbCableDetected();                                                  
const char* batteryStateText();
const char* chargeStateText();
bool batteryLow();
bool batteryCritical();
bool battery(uint16_t& millivolts, uint8_t& percent);
int encoderPending();
int takeEncoderStep();
struct EncoderStatus {
    uint32_t rawPlus=0,rawMinus=0,invalid=0,edgesA=0,edgesB=0,stepsPlus=0,stepsMinus=0,maxGap=0,dropped=0;
    uint8_t ab=3,mode=2;
    bool background=false;
};
EncoderStatus encoderStatus();
uint8_t encoderMode();
bool saveEncoderMode(uint8_t edges);
void encoderCapture(bool on);
void encoderTrialMode(uint8_t edges);
bool oledWrite(uint8_t address, uint8_t control, const uint8_t* data, size_t size);
bool oledProbe(uint8_t address);
struct MCPState {
    uint8_t iocon = 255, directionA = 255, directionB = 255;
    uint8_t latchA = 255, latchB = 255, pinsA = 255, pinsB = 255;
    uint32_t encoderPlus = 0, encoderMinus = 0;
    uint32_t encoderInvalid = 0, encoderMaxGapMicros = 0;
};
bool inspectMCP(MCPState& state);
bool readFPC(uint8_t& bits);                                                                            
                                                                                  
uint8_t diagnosticRead(uint8_t address, uint8_t reg, uint8_t* data, size_t size);
bool diagnosticAmp(bool enabled);
bool amplifierEnabled();                                                         
const char* outputError();                                                   
bool diagnosticVibration(bool enabled);                                   
                                                                              
void menuHaptic();
void buttonHaptic();
void cancelMenuHaptic();
bool hapticCommand(const char* command);                                                         
                                                                            
bool setBoostAwake(bool enabled);
bool diagnosticUSBHost(bool enabled);                                               
}
#endif
