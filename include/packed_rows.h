#pragma once
#include <stdint.h>

namespace PackedRows {

                                                                              
                                                                          
template<class Pixel> struct Image {
    const uint8_t* data;
    const uint32_t* offsets;

    void decode(unsigned row, Pixel* output) const {
        const uint8_t* current = data + offsets[row];
        const uint8_t* end = data + offsets[row + 1];
        while (current < end) {
            const uint8_t command = *current++;
            unsigned length = (command & 127) + 1;
            if (command & 128) {
                const Pixel value = read(current);
                while (length--) *output++ = value;
            } else {
                while (length--) *output++ = read(current);
            }
        }
    }

private:
    static Pixel read(const uint8_t*& current) {
        uint16_t value = *current++;
        if (sizeof(Pixel) == 2) value |= uint16_t(*current++) << 8;
        return Pixel(value);
    }
};

}                        
