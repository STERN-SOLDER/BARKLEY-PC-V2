#pragma once
#include "esp_app_format.h"
#include <cstddef>
using esp_err_t=int;using esp_ota_handle_t=unsigned;
constexpr int ESP_OK=0,ESP_PARTITION_TYPE_APP=0,ESP_PARTITION_SUBTYPE_APP_OTA_0=16,ESP_PARTITION_SUBTYPE_APP_OTA_1=17;
struct esp_partition_t {uint32_t address,size;int subtype;};
const esp_partition_t* esp_ota_get_running_partition();const esp_partition_t* esp_partition_find_first(int,int,const char*);
esp_err_t esp_ota_get_partition_description(const esp_partition_t*,esp_app_desc_t*);
esp_err_t esp_partition_read(const esp_partition_t*,uint32_t,void*,size_t);
esp_err_t esp_ota_begin(const esp_partition_t*,size_t,esp_ota_handle_t*);esp_err_t esp_ota_write(esp_ota_handle_t,const void*,size_t);esp_err_t esp_ota_end(esp_ota_handle_t);esp_err_t esp_ota_abort(esp_ota_handle_t);esp_err_t esp_ota_set_boot_partition(const esp_partition_t*);
inline const char* esp_err_to_name(int){return "MOCK_ERROR";}
