#pragma once
enum {ESP_RST_SW=3,ESP_RST_DEEPSLEEP=8,ESP_RST_POWERON=1};
inline int mockResetCause=ESP_RST_SW;inline int esp_reset_reason(){return mockResetCause;}
