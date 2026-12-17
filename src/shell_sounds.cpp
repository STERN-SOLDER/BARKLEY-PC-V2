#include "shell_sounds.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include <Arduino.h>
#include <Preferences.h>
#include <atomic>
#include <cstring>
#include "mp3_speaker.h"
#include "s3_board.h"
#include "system_settings.h"
#include "shell_sound_data.h"
#include "encoder_click_data.h"

namespace ShellSounds {
namespace {
constexpr uint32_t IDLE_MS = 150;                                                
constexpr uint8_t ENCODER_MAX_GAIN = 28;
constexpr uint8_t ENCODER = uint8_t(Effect::Encoder);
constexpr uint32_t PCM_REPEAT = MP3Speaker::RATE / EncoderClickData::SAMPLE_RATE;
static_assert(MP3Speaker::RATE % EncoderClickData::SAMPLE_RATE == 0, "Exact shell PCM sample repeat");
constexpr uint32_t RETRY_MS = 250;

Config saved;
bool loaded = false;
bool owned = false;
bool idle = false;
bool retry = false;
uint32_t idleAt = 0;
uint32_t faultAt = 0;
bool encoderSound = true;

                                                                              
                                                                               
std::atomic<uint32_t> queued{0};
std::atomic<uint32_t> playing{0};
uint32_t cursor = 0;
uint32_t repeatsLeft = 0;
uint16_t word = 0;
uint8_t gain = 0;

int32_t readPCM(uint8_t* out, int32_t size) {
    if (size < 0 || (size & 3)) return -1;

    uint32_t effect = playing.load();
    uint32_t pending = queued.load();
    const uint8_t waiting = uint8_t(pending);
                                                                               
    if (waiting && waiting >= effect &&
        (waiting != ENCODER || !effect)) {
        const uint32_t request = queued.exchange(0);
        effect = uint8_t(request);
        gain = request >> 8;
        cursor = 0;
        repeatsLeft = 0;
        playing.store(effect);
    } else if (waiting && waiting < effect) {
                                                                             
        queued.compare_exchange_strong(pending, 0);
    }

    if (!effect || !size) return 0;
    const auto& clip = ShellSoundData::clips[effect];
    int32_t written = 0;
    while (written < size && (cursor < clip.samples || repeatsLeft)) {
        if (!repeatsLeft) {
            const int32_t sample = int32_t(clip.pcm[cursor]) * 256;
            word = uint16_t(sample * gain / 100);
            ++cursor;
            repeatsLeft = PCM_REPEAT;
        }
        out[written++] = uint8_t(word);
        out[written++] = uint8_t(word >> 8);
        out[written++] = uint8_t(word);
        out[written++] = uint8_t(word >> 8);
        --repeatsLeft;
    }
    if (cursor == clip.samples && !repeatsLeft) playing.store(0);
                                                                                          
    if (written < size) std::memset(out + written, 0, size - written);
    return size;
}

void load() {
    if (loaded) return;
    loaded = true;
    Preferences preferences;
    uint32_t packed = 0;
    if (preferences.begin("bpc-shellfx", true)) {
        packed = preferences.getUInt("settings", 0);
        preferences.end();
    }
    if ((packed & 0xffff0000) == 0x53460000 && (packed & 255) <= 1 &&
        ((packed >> 8) & 255) <= 100) {
        saved.enabled = uint8_t(packed);
        saved.volume = uint8_t(packed >> 8);
    }
}

void release() {
    if (owned) {
        MP3Speaker::stop();
        owned = false;
    }
                                                                                
    queued.store(0);
    playing.store(0);
    idle = false;
}

void outputFailed() {
    release();
    retry = true;
    faultAt = millis();
}
}

Config config() {
    load();
    return saved;
}

bool configure(Config next) {
    load();
    if (next.enabled > 1 || next.volume > 100) return false;
    if (next.enabled == saved.enabled && next.volume == saved.volume) return true;
    Preferences preferences;
    if (!preferences.begin("bpc-shellfx", false)) return false;
    const uint32_t packed = 0x53460000 | (uint32_t(next.volume) << 8) | next.enabled;
    const bool ok = preferences.putUInt("settings", packed) == 4;
    preferences.end();
    if (ok) {
        saved = next;
        if (!next.enabled || !next.volume) stop();
    }
    return ok;
}

void play(Effect effect) {
    load();
    if (effect == Effect::None || !saved.enabled || !saved.volume ||
        SystemSettings::energySaving()) return;

    const uint32_t priority = uint8_t(effect);
    if (priority > uint8_t(Effect::Cancel) ||
        priority < uint8_t(queued.load()) || priority < playing.load()) return;

    uint8_t level = saved.volume;
    if (priority == ENCODER) {
        if (!encoderSound || uint8_t(queued.load()) == ENCODER) return;
        if (level > ENCODER_MAX_GAIN) level = ENCODER_MAX_GAIN;
    }

    queued.store((uint32_t(level) << 8) | priority);
    idle = false;
}

void poll() {
    load();
    if (!saved.enabled || !saved.volume || SystemSettings::energySaving() ||
        !S3Board::physicalDisplaySupplyEnabled()) {
        stop();
        return;
    }

    const uint32_t now = millis();
    if (owned) {
        MP3Speaker::poll();
        if (!MP3Speaker::ready()) {
            outputFailed();
            return;
        }
        if (queued.load() || playing.load()) {
            idle = false;
        } else if (!idle) {
            idle = true;
            idleAt = now;
        } else if (uint32_t(now - idleAt) >= IDLE_MS) {
            release();
        }
        return;
    }

    if (retry && uint32_t(now - faultAt) < RETRY_MS) {
        queued.store(0);
        return;
    }
    retry = false;
    if (!queued.load()) return;
    if (!MP3Speaker::begin(readPCM)) {
        outputFailed();
        return;
    }
    owned = true;
    if (!MP3Speaker::setPlaying(true)) outputFailed();
}

bool encoderEnabled() { return encoderSound; }

void setEncoderEnabled(bool enabled) {
    encoderSound = enabled;
    uint32_t pending = queued.load();
    if (!enabled && uint8_t(pending) == ENCODER)
        queued.compare_exchange_strong(pending, 0);
}

void stop() {
    release();
    retry = false;
}
}
#endif
