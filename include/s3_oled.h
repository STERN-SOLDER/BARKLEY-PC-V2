#pragma once
#include <Adafruit_SSD1306.h>
                                                                              
class S3OLED : public Adafruit_SSD1306 {
public:
    S3OLED();
    bool begin(uint8_t vcs = SSD1306_SWITCHCAPVCC, uint8_t address = 0x3C,
               bool reset = false, bool periphBegin = false);
    void display();
};
