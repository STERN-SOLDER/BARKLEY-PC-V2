#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <vector>
constexpr int ESP_OK=0,ESP_PARTITION_TYPE_DATA=1,ESP_PARTITION_SUBTYPE_DATA_SPIFFS=0x82;
struct esp_partition_t{uint32_t address,size;};
extern std::vector<uint8_t> flash;
inline const esp_partition_t* esp_partition_find_first(int type,int subtype,const char* name){
 static esp_partition_t partition{0x810000,0x17e0000};
 return type==1&&subtype==0x82&&!strcmp(name,"spiffs")?&partition:nullptr;
}
inline int esp_partition_read(const esp_partition_t*,size_t offset,void* output,size_t bytes){
 if(offset>flash.size()||bytes>flash.size()-offset)return -1;
 memcpy(output,flash.data()+offset,bytes);return ESP_OK;
}
