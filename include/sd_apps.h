#pragma once
#include <SD.h>
namespace SDApps {
struct App { char id[25], label[27], role[32], version[32]; };
using VerifyProgress=void (*)(const char*,uint8_t);
bool inspect(File& file, App& app, bool verifyImage=false, uint8_t* completeSHA=nullptr, VerifyProgress progress=nullptr, uint8_t* workspace=nullptr, size_t workspaceBytes=0, uint8_t* snapshot=nullptr, size_t snapshotBytes=0);
void scan();
int count();
const App* get(int index);
const App* find(const char* id);
bool safeName(const char* name);
}
