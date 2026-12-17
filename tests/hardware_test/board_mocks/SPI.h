#pragma once
#include <cstdint>
#define FSPI 1
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings{ SPISettings(int,int,int){} };
struct SPIClass { SPIClass(int){} void begin(int,int,int,int);void beginTransaction(SPISettings){};void endTransaction(){};uint8_t transfer(uint8_t); };
