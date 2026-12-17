#include "app_loader.h"
#include "app_boot.h"
#include "target_config.h"
#include "sd_apps.h"
#include "io_workspace.h"
#include "keypad.h"
#include <Arduino.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_app_format.h>
#include <esp_system.h>
#include <mbedtls/sha256.h>
#include <string.h>

namespace AppLoader {
namespace {
struct Snapshot {
    uint8_t* data=nullptr;
    explicit Snapshot(size_t size){
#if CONFIG_IDF_TARGET_ESP32S3
        data=static_cast<uint8_t*>(heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#else
        (void)size;
#endif
    }
    ~Snapshot(){if(data)heap_caps_free(data);}
};
bool fail(char* error, size_t capacity, const char* message, esp_err_t result = ESP_OK) {
    if (result == ESP_OK) snprintf(error, capacity, "%s", message);
    else snprintf(error, capacity, "%s: %s", message, esp_err_to_name(result));
    Serial.printf("SD app: %s\n", error); return false;
}
int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
bool readHash(const char* path, uint8_t digest[32]) {
    File file = SD.open(path, FILE_READ);
    if (!file || file.isDirectory()) return false;
    char text[65];
    const int n = file.read(reinterpret_cast<uint8_t*>(text), sizeof(text));
    if (n < 64 || n > 65 || (n == 65 && text[64] != ' ' && text[64] != '\t' &&
                   text[64] != '\n' && text[64] != '\r')) return false;
    for (int i = 0; i < 32; ++i) {
        const int hi = hex(text[i * 2]), lo = hex(text[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        digest[i] = uint8_t(hi * 16 + lo);
    }
    return true;
}
void report(Progress progress, const char* phase, uint32_t done, uint32_t total) {
    if (progress) progress(phase, uint8_t(uint64_t(done) * 100 / total));
}
bool sameInstalledImage(const esp_partition_t* slot, uint32_t size,
                        const uint8_t expected[32],const esp_app_desc_t& wanted,Progress progress,uint8_t* data,size_t capacity) {
    esp_app_desc_t installed={};
    if(esp_ota_get_partition_description(slot,&installed)!=ESP_OK||memcmp(installed.project_name,wanted.project_name,32)||memcmp(installed.version,wanted.version,32)||memcmp(installed.app_elf_sha256,wanted.app_elf_sha256,32))return false;
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    bool ok = mbedtls_sha256_starts_ret(&context, 0) == 0;
    uint8_t digest[32]; uint32_t done = 0;
    while (ok && done < size) {
        const size_t count = min(uint32_t(capacity), size - done);
        ok = esp_partition_read(slot, done, data, count) == ESP_OK;
        if (ok) ok = mbedtls_sha256_update_ret(&context, data, count) == 0;
        done += count; report(progress, "Checking app slot", done, size); delay(0);
    }
    if (ok) ok = mbedtls_sha256_finish_ret(&context, digest) == 0;
    mbedtls_sha256_free(&context);
    return ok && memcmp(digest, expected, sizeof(digest)) == 0;
}
}

bool launch(const char* id, const char* role, char* error, size_t capacity, Progress progress) {
    if (!SDApps::safeName(id) || strlen(id)>24 || !strncmp(role,"STERN_SHELL",11))
        return fail(error, capacity, "Invalid SD application identity");
    const String binPath=String("/apps/")+id+".bin", hashPath=String("/apps/")+id+".sha256";
    const esp_partition_t* shell = esp_ota_get_running_partition();
    const esp_partition_t* slot = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, "app1");
    esp_app_desc_t description = {};
    if (!shell || !slot || shell->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
        shell->address != 0x10000 || shell->size != TargetConfig::SHELL_SIZE ||
        slot->address != TargetConfig::APP_ADDRESS || slot->size != TargetConfig::APP_SIZE ||
        esp_ota_get_partition_description(shell, &description) != ESP_OK ||
        strncmp(description.project_name, AppBoot::SHELL_ROLE, sizeof(description.project_name)))
        return fail(error, capacity, "Upload shell 0.2.0 to app0 by USB first");
    File file = SD.open(binPath.c_str(), FILE_READ);
    if (!file || file.isDirectory()) return fail(error, capacity, "Missing application BIN on SD");
    const uint32_t size = file.size();
    uint8_t prefix[sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t)];
    if (size < sizeof(prefix) || size > slot->size || file.read(prefix, sizeof(prefix)) != sizeof(prefix))
        return fail(error, capacity, "App image size is invalid for app1");
    esp_image_header_t header;
    memcpy(&header, prefix, sizeof(header));
    memcpy(&description, prefix + sizeof(header) + sizeof(esp_image_segment_header_t), sizeof(description));
    if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != TargetConfig::CHIP_ID ||
        header.segment_count < 1 || header.segment_count > 16 || header.hash_appended != 1 ||
        description.magic_word != ESP_APP_DESC_MAGIC_WORD ||
        strncmp(description.project_name, role, sizeof(description.project_name)))
        return fail(error, capacity, "App identity does not match this menu item");
    uint8_t expected[32],digest[32];
    if(!readHash(hashPath.c_str(),expected))return fail(error,capacity,"Missing or invalid app SHA256 file");
                                                                               
                                                                                 
    AppIO::Workspace workspace(nullptr,AppIO::LAUNCH_BLOCK);
    if(!workspace)return fail(error,capacity,"Not enough internal RAM for app loading");
    uint8_t* const data=workspace.data();const size_t blockSize=workspace.capacity();
    Snapshot snapshot(size);
    Serial.printf("SD app loader: %u-byte blocks; %s\n",unsigned(blockSize),snapshot.data?"PSRAM snapshot / one SD pass":"streaming fallback");
    SDApps::App checked;
    if(!SDApps::inspect(file,checked,true,digest,progress,data,blockSize,snapshot.data,snapshot.data?size:0)||strcmp(checked.id,id)||strcmp(checked.role,role))
        return fail(error,capacity,"Incompatible or damaged ESP32 application");
    if (memcmp(expected, digest, sizeof(digest))) return fail(error, capacity, "App SHA256 mismatch; copy both files again");

    if (!sameInstalledImage(slot,size,expected,description,progress,data,blockSize)) {
        if (!snapshot.data&&!file.seek(0)) return fail(error, capacity, "Cannot rewind app file");
        if (progress) progress("Installing to app1", 0);
        esp_ota_handle_t handle = 0;
        esp_err_t result = esp_ota_begin(slot, size, &handle);
        if (result != ESP_OK) return fail(error, capacity, "Cannot begin app install", result);
        mbedtls_sha256_context context;
        mbedtls_sha256_init(&context);
        bool ok = mbedtls_sha256_starts_ret(&context, 0) == 0;
        uint32_t done = 0;
        while (ok && done < size) {
            const size_t count = min(uint32_t(blockSize), size - done);
            if(snapshot.data)memcpy(data,snapshot.data+done,count);
            else if (file.read(data, count) != count) { ok = false; break; }
            ok = mbedtls_sha256_update_ret(&context, data, count) == 0;
            if (ok) { result = esp_ota_write(handle, data, count); ok = result == ESP_OK; }
            done += count; report(progress, "Installing to app1", done, size); delay(0);
        }
        if (ok) ok = mbedtls_sha256_finish_ret(&context, digest) == 0 &&
                     memcmp(digest, expected, sizeof(digest)) == 0;
        mbedtls_sha256_free(&context);
        if (!ok) {
            esp_ota_abort(handle);
            return fail(error, capacity, "App install interrupted or SD changed", result);
        }
        if (progress) progress("Verifying ESP image", 100);
        result = esp_ota_end(handle);                                          
        if (result != ESP_OK) return fail(error, capacity, "ESP image validation failed", result);
    } else Serial.println("SD app: matching app1 already installed; no rewrite");
    file.close();
    const esp_err_t result = esp_ota_set_boot_partition(slot);
    if (result != ESP_OK) return fail(error, capacity, "Cannot select app1", result);
    if (progress) progress("Starting application", 100);
    Serial.printf("Starting SD application %s / app1\n",id); Serial.flush();
    Keypad.prepareHandoff();
    esp_restart();
    return true;
}
bool launchImages(char* error,size_t capacity,Progress progress) {
    return launch("images",AppBoot::IMAGES_ROLE,error,capacity,progress);
}
}
