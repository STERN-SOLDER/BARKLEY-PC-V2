"""Pack unsigned 8-bit, 11025 Hz mono WAV effects into signed PCM for firmware."""
from pathlib import Path
import hashlib
import wave

root = Path(__file__).resolve().parents[1]
sounds = root / "assets/sounds"


def pcm_array(filename, symbol):
    source = sounds / (filename + ".wav")
    with wave.open(str(source), "rb") as audio:
        if (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) != (1, 1, 11025):
            raise ValueError(f"{source.name} must be unsigned 8-bit mono PCM at 11025 Hz")
        pcm = [sample - 128 for sample in audio.readframes(audio.getnframes())]

    return [
        f"// {source.name} SHA256 {hashlib.sha256(source.read_bytes()).hexdigest()}",
        f"constexpr int8_t {symbol}[] = {{",
        *(",".join(map(str, pcm[i:i + 24])) + "," for i in range(0, len(pcm), 24)),
        "};",
    ]


encoder = ["#pragma once", "#include <stdint.h>", "namespace EncoderClickData {",
           "constexpr uint32_t SAMPLE_RATE = 11025;", *pcm_array("encoder_safe_click", "pcm"), "}"]
(root / "include/encoder_click_data.h").write_text("\n".join(encoder) + "\n", encoding="utf-8")

parts = ["#pragma once", '#include "encoder_click_data.h"', "namespace ShellSoundData {",
         "struct Clip {const int8_t* pcm; uint32_t samples;};"]
for filename, symbol in [("app_open", "enter"), ("queue_success", "success"), ("transfer_cancel", "cancel")]:
    parts.extend(pcm_array(filename, symbol))
parts.extend([
    "constexpr Clip clips[] = {",
    "    {nullptr, 0}, {EncoderClickData::pcm, sizeof(EncoderClickData::pcm)},",
    "    {enter, sizeof(enter)}, {success, sizeof(success)}, {cancel, sizeof(cancel)},",
    "};",
    "}",
])
(root / "include/shell_sound_data.h").write_text("\n".join(parts) + "\n", encoding="utf-8")
