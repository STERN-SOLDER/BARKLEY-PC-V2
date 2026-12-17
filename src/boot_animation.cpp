#include "boot_animation.h"
#include "boot_animation_data.h"
#include "hardware.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include <esp32s3/rom/miniz.h>
#include "status_led.h"
#else
#include <esp32/rom/miniz.h>
#endif
#include <new>



namespace {
                                                                       
constexpr unsigned ROWS = 8;
struct Work {
    tinfl_decompressor inflate;
    uint8_t indices[BootAnimationData::WIDTH * BootAnimationData::HEIGHT];
    uint16_t pixels[BootAnimationData::WIDTH * ROWS];
};
}

void showBootAnimation() {
    using namespace BootAnimationData;
                                                                                   
    if (tft.width() != WIDTH || tft.height() != HEIGHT) return;
    Work* work = new(std::nothrow) Work;
    if (!work) return;

    tft.resetViewport();
    const bool oldSwap = tft.getSwapBytes();
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);
    uint32_t next = millis();
    for (unsigned frame = 0; frame < COUNT; ++frame) {
        tinfl_init(&work->inflate);
        size_t input = SIZES[frame], output = sizeof(work->indices);
        const tinfl_status status = tinfl_decompress(&work->inflate,
            DATA + OFFSETS[frame], &input, work->indices, work->indices, &output,
            TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        if (status != TINFL_STATUS_DONE || input != SIZES[frame] || output != sizeof(work->indices)) break;
        bool valid = true;
        for (unsigned y = 0; y < HEIGHT; y += ROWS) {
            const unsigned rows = HEIGHT - y < ROWS ? HEIGHT - y : ROWS;
            const unsigned count = WIDTH * rows;
            const uint8_t* source = work->indices + y * WIDTH;
            for (unsigned pixel = 0; pixel < count; ++pixel) {
                const unsigned index = source[pixel];
                if (index >= COLOURS) { valid = false; break; }
                work->pixels[pixel] = PALETTE[index];
            }
            if (!valid) break;
            tft.pushImage(0, y, WIDTH, rows, work->pixels);
            delay(0);
        }
        if (!valid) break;
        next += DURATIONS[frame];
#if CONFIG_IDF_TARGET_ESP32S3
        StatusLED::poll();
#endif
        while (int32_t(next - millis()) > 0) {
#if CONFIG_IDF_TARGET_ESP32S3
            StatusLED::poll();
#endif
            delay(1);
        }
    }
    tft.setSwapBytes(oldSwap);
    tft.fillScreen(TFT_BLACK);
    delete work;
}
