#pragma once
enum{ESP_RST_POWERON=1,ESP_RST_BROWNOUT=2,ESP_RST_SW=3,ESP_RST_UNKNOWN=4};
inline int resetCause=ESP_RST_SW;inline int esp_reset_reason(){return resetCause;}
