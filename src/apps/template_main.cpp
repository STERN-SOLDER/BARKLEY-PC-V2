                                                                
#include <Arduino.h>
#include "hardware.h"
#include "keypad.h"
#include "app_boot.h"
#include "ui_theme.h"
#include "system_settings.h"

void drawApplication(){
    const auto& theme = UITheme::load();
    tft.fillScreen(TFT_BLACK);SystemUI::invalidate();
    tft.setTextFont(1); tft.setTextColor(theme.light,TFT_BLACK); tft.setTextSize(2);
    tft.setCursor(24,70); tft.print("MY SD APPLICATION");
    tft.setTextSize(1); tft.setTextColor(theme.dim,TFT_BLACK);
    tft.setCursor(24,130); tft.print("ESC: return to BARKLEYS PC");
}
void setup() {

    Serial.begin(115200);
    char error[104];
    if (!AppBoot::armShellReturn(error, sizeof(error))) {
        Serial.println(error);
        while (true) delay(100);
    }
    SystemSettings::useApplicationSettings("bpc-myapp");
    initDisplays(); Keypad.begin();
    SystemUI::setRedraw(drawApplication);drawApplication();
}
void loop() {
    SystemUI::Frame systemFrame;
    for (int i=0; i<16 && Keypad.available()>0; ++i) {
        BPCInput::Event event;
        if (!Keypad.readInput(event) || !event.pressed()) continue;
                                                                                 
                                                                          
        if (event.key==KEY_ESC
#if !CONFIG_IDF_TARGET_ESP32S3
            || event.key==KEY_MENU
#endif
        ) {
            char error[104];
            if (!AppBoot::returnToShell(error,sizeof(error))) Serial.println(error);
        }
    }
    delay(5);
}
