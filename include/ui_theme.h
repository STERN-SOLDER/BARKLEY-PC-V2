#pragma once
#include <stdint.h>
#include <Preferences.h>
#include "system_settings.h"

                                                                            
                                                                          
                                                                          
namespace UITheme {
struct Palette { const char* name; uint16_t dim; uint16_t light; };
constexpr Palette themes[] = {
    {"Original gold", 0x9300, 0xFE60}, {"Green", 0x03C0, 0x07E0},
    {"White", 0x8410, 0xFFFF}, {"Cyan", 0x0410, 0x07FF},
    {"Khaki", 0x6B68, 0xBDAD}, {"Olive", 0x63A7, 0xA5CC},
    {"Violet", 0x7A95, 0xB3DF}, {"Red", 0xB9E8, 0xFAAA},
    {"Amber", 0x92E2, 0xFDC6}, {"Blue", 0x4334, 0x753F},
    {"Orange", 0xAAA4, 0xFC47}, {"Pink", 0xA24E, 0xFC18}
};
constexpr uint8_t COUNT = sizeof(themes) / sizeof(themes[0]);
inline const Palette& get(uint8_t id) { return themes[id < COUNT ? id : 0]; }
inline uint8_t loadId() {
#if CONFIG_IDF_TARGET_ESP32S3
    return SystemSettings::get().theme;
#else
    uint8_t id = 0;
    Preferences settings;
    if (settings.begin("stern-shell", true)) {
        id = settings.getUChar("theme", 0); settings.end();
    }
    return id < COUNT ? id : 0;
#endif
}
inline const Palette& load() { return get(loadId()); }
}
