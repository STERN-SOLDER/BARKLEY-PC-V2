#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace MessengerWire {

constexpr uint8_t TEXT_MAX = 96;
constexpr uint8_t FIRST_SMILE = 0x80;
constexpr uint8_t SMILES = 8;
constexpr size_t HEADER = 13;
constexpr size_t TAG = 12;
constexpr size_t INVITE = 8;
constexpr size_t MAX_PACKET = HEADER + TEXT_MAX + TAG;

enum class Kind : uint8_t { Invite = 1, Ping, Pong, Text, Ack };

struct Frame {
    Kind kind;
    uint32_t session;
    uint32_t number;
    uint8_t length;
    const uint8_t* data;
};

inline bool validText(const uint8_t* data, size_t length) {
    if (!length || length > TEXT_MAX) return false;
    for (size_t i = 0; i < length; ++i) {
        const uint8_t c = data[i];
        if ((c < 32 || c > 126) && (c < FIRST_SMILE || c >= FIRST_SMILE + SMILES))
            return false;
    }
    return true;
}

inline bool valid(const Frame& frame) {
    if (!frame.session) return false;
    switch (frame.kind) {
        case Kind::Invite: return !frame.number && frame.length == INVITE;
        case Kind::Ping:
        case Kind::Pong: return !frame.number && !frame.length;
        case Kind::Text: return frame.number && validText(frame.data, frame.length);
        case Kind::Ack: return frame.number && !frame.length;
    }
    return false;
}

inline void store32(uint8_t* out, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) out[i] = uint8_t(value >> (8 * i));
}

inline uint32_t load32(const uint8_t* in) {
    return uint32_t(in[0]) | uint32_t(in[1]) << 8 | uint32_t(in[2]) << 16 | uint32_t(in[3]) << 24;
}

inline size_t bodySize(const Frame& frame) {
    return HEADER + frame.length;
}

inline size_t encode(const Frame& frame, uint8_t* out) {
    if (!valid(frame)) return 0;
    out[0] = 'S';
    out[1] = 'M';
    out[2] = 1;
    out[3] = uint8_t(frame.kind);
    store32(out + 4, frame.session);
    store32(out + 8, frame.number);
    out[12] = frame.length;
    if (frame.length) memcpy(out + HEADER, frame.data, frame.length);
    return bodySize(frame);
}

inline bool decode(const uint8_t* data, size_t size, Frame& frame) {
    if (size < HEADER || size > MAX_PACKET || data[0] != 'S' || data[1] != 'M' || data[2] != 1)
        return false;
    frame = {Kind(data[3]), load32(data + 4), load32(data + 8), data[12], data + HEADER};
    const size_t tagSize = frame.kind == Kind::Invite ? 0 : TAG;
    return size == HEADER + frame.length + tagSize && valid(frame);
}

struct Seen {
    struct Id { uint32_t session, number; };
    Id recent[16]{};
    uint8_t next = 0;

    bool add(uint32_t session, uint32_t number) {
        for (const auto& id : recent)
            if (id.session == session && id.number == number) return false;
        recent[next] = {session, number};
        next = (next + 1) % (sizeof(recent) / sizeof(recent[0]));
        return true;
    }
};

}                           
