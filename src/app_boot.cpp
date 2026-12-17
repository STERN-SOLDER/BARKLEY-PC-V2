#include "app_boot.h"
#include "target_config.h"
#include "keypad.h"
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_app_format.h>
#include <esp_system.h>
#include <Preferences.h>
#include <string.h>

namespace AppBoot {
bool armShellReturn(char* error, size_t capacity) {
                                                                                
                                                                                
    static bool resetChecked = false;
    if (!resetChecked) {
        resetChecked = true;
        const auto reset = esp_reset_reason();
        if (reset == ESP_RST_POWERON || reset == ESP_RST_BROWNOUT || reset == ESP_RST_UNKNOWN) {
            Preferences p;
            if (p.begin("bpc-clock", false)) { p.remove("anchor"); p.end(); }
        }
    }
    const esp_partition_t* shell = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, "app0");
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (!shell || !running || shell->address != 0x10000 || shell->size != TargetConfig::SHELL_SIZE ||
        running->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1 ||
        running->address != TargetConfig::APP_ADDRESS || running->size != TargetConfig::APP_SIZE) {
        snprintf(error, capacity, "Unexpected app partition layout"); return false;
    }
    esp_app_desc_t description = {};
    if (esp_ota_get_partition_description(shell, &description) != ESP_OK ||
        strncmp(description.project_name, SHELL_ROLE, sizeof(description.project_name)) != 0) {
        snprintf(error, capacity, "Install shell 0.2.0 by USB first"); return false;
    }
    const esp_err_t result = esp_ota_set_boot_partition(shell);
    if (result != ESP_OK) {
        snprintf(error, capacity, "Cannot arm shell: %s", esp_err_to_name(result)); return false;
    }
    if (capacity) error[0] = 0;
    return true;
}

bool returnToShell(char* error, size_t capacity) {
    if (!armShellReturn(error, capacity)) return false;
    Keypad.prepareHandoff();
    Serial.println("Returning to STERN shell / app0");
    Serial.flush();
    esp_restart();
    return true;
}
}
