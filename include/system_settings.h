#pragma once
#include <stdint.h>
namespace SystemSettings {
struct Config {
 uint8_t theme=0,menuSize=1,splash=1,haptics=1,encoderReversed=0;
 uint8_t chargeCeiling=0,idleLED=0,energySaving=0,wifiEnabled=0,hapticLevel=2,ledLevel=3;
 uint8_t buttonHaptics=1;
};
constexpr uint8_t THEME_COUNT=12,LED_COUNT=5;
inline bool valid(const Config& c){return c.theme<THEME_COUNT&&(c.menuSize==1||c.menuSize==2)&&c.splash<=1&&c.haptics<=1&&c.buttonHaptics<=1&&c.encoderReversed<=1&&(c.chargeCeiling==0||c.chargeCeiling==75||c.chargeCeiling==80||c.chargeCeiling==90)&&c.idleLED<LED_COUNT&&c.energySaving<=1&&c.wifiEnabled<=1&&c.hapticLevel>=1&&c.hapticLevel<=5&&c.ledLevel>=1&&c.ledLevel<=5;}
const char* idleName(uint8_t id);
inline uint8_t ledPercent(uint8_t level){static const uint8_t p[]={1,3,6,10,15};return p[level>=1&&level<=5?level-1:2];}
#if CONFIG_IDF_TARGET_ESP32S3
void begin();void useApplicationSettings(const char* preferencesNamespace);const Config& get();bool apply(const Config& config);
bool hapticsEnabled();bool hapticsPreferred();bool setLEDLevel(uint8_t level);uint8_t hapticLevel();bool setHapticLevel(uint8_t level);bool setHapticsEnabled(bool enabled);
bool buttonHapticsEnabled();bool setButtonHapticsEnabled(bool enabled);
bool chargeLimit80();bool setChargeLimit80(bool enabled);                   
uint8_t chargeCeiling();bool setChargeCeiling(uint8_t percent);
bool encoderReversed();bool setEncoderReversed(bool reversed);
bool energySaving();bool setEnergySaving(bool enabled);
bool peripheral5VEnabled();bool setPeripheral5VEnabled(bool enabled);
bool setTheme(uint8_t id);bool setMenuSize(uint8_t size);bool setSplash(bool enabled);
bool setIdleLED(uint8_t id);bool setWiFiEnabled(bool enabled);uint32_t revision();
#else
inline void begin(){}inline void useApplicationSettings(const char*){}inline const Config& get(){static Config c;return c;}inline bool apply(const Config&){return false;}
inline bool setLEDLevel(uint8_t){return false;}inline uint8_t hapticLevel(){return 2;}inline bool setHapticLevel(uint8_t){return false;}inline bool hapticsEnabled(){return false;}inline bool hapticsPreferred(){return false;}inline bool setHapticsEnabled(bool){return false;}
inline bool buttonHapticsEnabled(){return false;}inline bool setButtonHapticsEnabled(bool){return false;}
inline bool chargeLimit80(){return false;}inline bool setChargeLimit80(bool){return false;}inline uint8_t chargeCeiling(){return 0;}inline bool setChargeCeiling(uint8_t){return false;}
inline bool encoderReversed(){return false;}inline bool setEncoderReversed(bool){return false;}
inline bool energySaving(){return false;}inline bool setEnergySaving(bool){return false;}
inline bool peripheral5VEnabled(){return true;}inline bool setPeripheral5VEnabled(bool){return false;}
inline bool setTheme(uint8_t){return false;}inline bool setMenuSize(uint8_t){return false;}inline bool setSplash(bool){return false;}inline bool setIdleLED(uint8_t){return false;}inline bool setWiFiEnabled(bool){return false;}inline uint32_t revision(){return 0;}
#endif
}
