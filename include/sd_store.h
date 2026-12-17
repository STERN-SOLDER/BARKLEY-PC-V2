#pragma once
#include <Arduino.h>
namespace SDStore {
constexpr const char* TEMP = "/bpc_tmp/data.part";
using Progress = void(*)(uint32_t done,uint32_t total);
bool recover(Progress progress = nullptr);
bool prepare();
bool publish(const char* path, bool app, const char* sha256, uint32_t size, Progress progress = nullptr);
bool hash(const char* path, char digest[65], Progress progress = nullptr);
bool musicValid(const char* path);
bool imageValid(const char* path, bool bmp);
}
