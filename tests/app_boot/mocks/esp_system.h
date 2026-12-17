#pragma once
enum esp_reset_reason_t {ESP_RST_POWERON,ESP_RST_BROWNOUT,ESP_RST_UNKNOWN,ESP_RST_SW};
inline esp_reset_reason_t esp_reset_reason(){return ESP_RST_SW;}
struct Restarted{};void esp_restart();
