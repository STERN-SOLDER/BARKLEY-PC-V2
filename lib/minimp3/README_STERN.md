# minimp3 in BARKLEYS PC

Source: https://github.com/lieff/minimp3
Pinned commit: ea99364f61c14656440e8d77e9c233ccf3124633
Bundled minimp3.h and LICENSE are unmodified. License: CC0 1.0.
Only src/apps/mp3/mp3_engine.cpp defines the implementation, with
MINIMP3_ONLY_MP3 and MINIMP3_NO_SIMD. No minimp3_ex or dynamic whole-file decode.
The app supplies bounded SD reads, a sparse frame index and PCM resampling.
MP3 decoding uses about 16 KiB of local scratch; mp3_player_main.cpp overrides
its Arduino loop task stack to 28672 bytes. Preserve this when changing the app.
