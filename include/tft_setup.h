#pragma once
#include <sdkconfig.h>

                                                                     
                                                                         
#define USER_SETUP_LOADED
#define USER_SETUP_INFO "STERN OS ST7789 / smooth UI"
#define ST7789_DRIVER
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define TFT_RGB_ORDER TFT_BGR
#define TFT_INVERSION_OFF
#if CONFIG_IDF_TARGET_ESP32S3
#define USE_HSPI_PORT
#define SUPPORT_TRANSACTIONS
#define TFT_MOSI 40
#define TFT_MISO 41
#define TFT_SCLK 39
#define TFT_CS 38
#define TFT_DC 18
                                                                           
#define TFT_RST -1
#else
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS 5
#define TFT_DC 2
#define TFT_RST 4
#endif
                                                      
#define SPI_FREQUENCY 40000000
#define SPI_READ_FREQUENCY 10000000
#define TFT_SPI_MODE SPI_MODE0
#define LOAD_GLCD

                                                                  
                                                                             
