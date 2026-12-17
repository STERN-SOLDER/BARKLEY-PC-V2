                                                                   
                                                                                  
#include <Arduino.h>
#include <esp_chip_info.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

#if !CONFIG_IDF_TARGET_ESP32S3
#error "barkley_s3_usb requires ESP32-S3; do not use the esp32dev environment"
#endif
#if ARDUINO_USB_CDC_ON_BOOT
#error "Use UART0 through CH340, not native USB CDC"
#endif

namespace {
constexpr size_t TEST_BYTES = 64 * 1024;
uint32_t lastHeartbeat = 0;
bool samplePassed = false;

void report() {
    esp_chip_info_t chip = {};
    esp_chip_info(&chip);
    Serial.println("\nBARKLEY PC V2 / S3 USB TEST 0.1.0");
    Serial.printf("Chip: %s, revision %u, cores %u, CPU %u MHz\n",
                  ESP.getChipModel(), chip.revision, chip.cores, ESP.getCpuFreqMHz());
    Serial.printf("Reset reason: %d\n", int(esp_reset_reason()));
    const uint32_t flashBytes = ESP.getFlashChipSize();
    Serial.printf("Flash detected: %lu bytes (%lu MiB), expected 32 MiB\n",
                  (unsigned long)flashBytes, (unsigned long)(flashBytes / (1024 * 1024)));
    if (flashBytes != 32UL * 1024 * 1024)
        Serial.println("WARNING: flash capacity differs from N32R16V. Check module marking.");
    Serial.printf("PSRAM init: %s\n", psramFound() ? "OK" : "NOT FOUND");
                                                                                        
    Serial.printf("PSRAM available to heap: %lu bytes; free: %lu bytes\n",
                  (unsigned long)ESP.getPsramSize(), (unsigned long)ESP.getFreePsram());
    Serial.printf("Internal heap free: %u bytes\n",
                  unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
    Serial.println("UART0 via CH340: running at 115200 baud");
    Serial.println("TFT / OLED / keypad / SD / power control: NOT INITIALISED");
    Serial.println("New-board schematic is required before the display shell can be enabled.");
    Serial.println("Commands: I = info, P = 64 KiB PSRAM test, H = help");
}

bool psramTest() {
    if (!psramFound()) {
        Serial.println("PSRAM sample: FAIL (not initialised)");
        return false;
    }
    auto* block = static_cast<uint8_t*>(heap_caps_malloc(TEST_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!block) {
        Serial.println("PSRAM sample: FAIL (64 KiB allocation failed)");
        return false;
    }
    volatile uint8_t* memory = block;
    bool ok = true;
    for (unsigned pass = 0; pass < 4 && ok; ++pass) {
        for (size_t i = 0; i < TEST_BYTES; ++i)
            memory[i] = uint8_t((i ^ (i >> 8)) + pass * 0x55U);
        for (size_t i = 0; i < TEST_BYTES; ++i) {
            const uint8_t wanted = uint8_t((i ^ (i >> 8)) + pass * 0x55U);
            if (memory[i] != wanted) {
                Serial.printf("PSRAM sample: FAIL at byte %u, pass %u\n", unsigned(i), pass);
                ok = false;
                break;
            }
        }
        delay(1);
    }
    heap_caps_free(block);
    if (ok) Serial.println("PSRAM sample: PASS (64 KiB only; not a full RAM certification)");
    return ok;
}
}

void setup() {
    Serial.begin(115200);
    delay(500);
    report();
    samplePassed = psramTest();
    lastHeartbeat = millis();
}

void loop() {
    for (unsigned i = 0; i < 16 && Serial.available(); ++i) {
        const int ch = Serial.read();
        if (ch == 'i' || ch == 'I' || ch == 'h' || ch == 'H') report();
        if (ch == 'p' || ch == 'P') samplePassed = psramTest();
    }
    const uint32_t now = millis();
    if (uint32_t(now - lastHeartbeat) >= 5000) {
        lastHeartbeat = now;
        Serial.printf("ALIVE uptime=%lu s, heap=%u, psram_sample=%s\n",
                      (unsigned long)(now / 1000),
                      unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                      samplePassed ? "PASS" : "FAIL");
    }
    delay(10);
}
