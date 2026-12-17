#pragma once
#include "sdk.h"
constexpr int WIFI_OFF=0;inline struct WiFiMock{int modeValue=-1;void mode(int x){modeValue=x;}}WiFi;
