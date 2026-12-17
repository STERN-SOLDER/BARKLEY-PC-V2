#pragma once
#include <Arduino.h>
#include "system_ui.h"
#include "system_tft.h"
#include <Adafruit_SSD1306.h>
#include <SD.h>

extern SystemTFT tft;
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_oled.h"
extern S3OLED display;
#else
extern Adafruit_SSD1306 display;
#endif
extern bool sdCardOK;
extern bool oledOK;
extern uint8_t oledAddress;

void initDisplays();
bool mountSD(bool createFolders = true);

                                                                               
bool presentOLED(bool force = false);
                                                                     
void pollLidOLED();
void setOffscreenOLEDApplication(bool enabled);                                      

                                                                               
bool displaysReady();
