#pragma once
struct esp_app_desc_t{char project_name[32];unsigned char app_elf_sha256[32];};
inline esp_app_desc_t appDescription={"STERN_SHELL_V1",{1}};
inline const esp_app_desc_t* esp_ota_get_app_description(){return &appDescription;}
