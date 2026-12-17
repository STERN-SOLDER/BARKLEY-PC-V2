#pragma once
#include <stdint.h>
#define ESP_IMAGE_HEADER_MAGIC 0xe9
#define ESP_APP_DESC_MAGIC_WORD 0xabcd5432
#pragma pack(push,1)
struct esp_image_header_t {uint8_t magic,segment_count,unused[10];uint16_t chip_id;uint8_t reserved[9],hash_appended;};
struct esp_image_segment_header_t {uint32_t load_addr,data_len;};
struct esp_app_desc_t {uint32_t magic_word,secure_version,reserved1[2];char version[32],project_name[32],time[16],date[16],idf_ver[32];uint8_t app_elf_sha256[32];uint32_t reserved2[20];};
#pragma pack(pop)
static_assert(sizeof(esp_app_desc_t)==256,"real descriptor size");static_assert(sizeof(esp_image_header_t)==24,"real header size");
