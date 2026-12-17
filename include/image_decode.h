#pragma once
#include <stddef.h>
#include <stdint.h>

                                                                             
namespace ImageDecode {
struct Input {
    void* context;
    uint32_t size;
    bool (*readAt)(void* context, uint32_t offset, uint8_t* data, size_t length);
};
struct Output {
    void* context;
    void (*row)(void* context, int y, const uint16_t* pixels, int width);
};
bool raw(const Input& input, const Output& output, char* error, size_t capacity);
bool bmp(const Input& input, const Output& output, char* error, size_t capacity);
}
