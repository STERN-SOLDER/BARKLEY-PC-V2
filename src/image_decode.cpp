                                                                          
#include "image_decode.h"
#include <stdio.h>
#include <string.h>

namespace ImageDecode {
namespace {
uint16_t le16(const uint8_t* p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
bool fail(char* error, size_t capacity, const char* message) {
    snprintf(error, capacity, "%s", message); return false;
}
}

bool raw(const Input& input, const Output& output, char* error, size_t capacity) {
    if (input.size != 320u * 240u * 2u)
        return fail(error, capacity, "RAW needs 320x240 RGB565 / 153600 bytes");
    uint8_t data[640];
    uint16_t pixels[320];
    for (int y = 0; y < 240; ++y) {
        if (!input.readAt(input.context, uint32_t(y) * 640, data, sizeof(data)))
            return fail(error, capacity, "RAW read failed / SD removed?");
        for (int x = 0; x < 320; ++x) pixels[x] = le16(data + x * 2);
        output.row(output.context, y, pixels, 320);
    }
    if (capacity) error[0] = 0;
    return true;
}

bool bmp(const Input& input, const Output& output, char* error, size_t capacity) {
    uint8_t header[54];
    if (input.size < sizeof(header) || !input.readAt(input.context, 0, header, sizeof(header)))
        return fail(error, capacity, "BMP header is incomplete");
    const uint32_t dib = le32(header + 14), offset = le32(header + 10);
    const uint32_t fileSize = le32(header + 2);
    const int32_t width = int32_t(le32(header + 18)), height = int32_t(le32(header + 22));
    if (le16(header) != 0x4D42 || dib < 40 || uint64_t(dib) + 14 > input.size ||
        offset < uint64_t(dib) + 14 || le16(header + 26) != 1 ||
        le16(header + 28) != 24 || le32(header + 30) != 0)
        return fail(error, capacity, "Use uncompressed 24-bit BMP");
    if (width != 320 || (height != 240 && height != -240))
        return fail(error, capacity, "BMP needs exactly 320x240 pixels");
    constexpr uint32_t stride = (320 * 3 + 3) & ~3u;
    const uint64_t end = uint64_t(offset) + stride * 240u;
    if (end > input.size || (fileSize && (fileSize < end || fileSize > input.size)))
        return fail(error, capacity, "BMP pixel data is truncated");
    uint8_t data[stride];
    uint16_t pixels[320];
    for (int storedY = 0; storedY < 240; ++storedY) {
        if (!input.readAt(input.context, offset + uint32_t(storedY) * stride, data, sizeof(data)))
            return fail(error, capacity, "BMP read failed / SD removed?");
        for (int x = 0; x < 320; ++x) {
            const uint8_t b = data[x * 3], g = data[x * 3 + 1], r = data[x * 3 + 2];
            pixels[x] = uint16_t((r & 0xF8) << 8) | uint16_t((g & 0xFC) << 3) | (b >> 3);
        }
        output.row(output.context, height < 0 ? storedY : 239 - storedY, pixels, 320);
    }
    if (capacity) error[0] = 0;
    return true;
}
}
