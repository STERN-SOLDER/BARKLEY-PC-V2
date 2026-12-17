#pragma once
constexpr int ESP_BT_CONTROLLER_STATUS_ENABLED=2;
inline int bleStatus=0;inline int esp_bt_controller_get_status(){return bleStatus;}
