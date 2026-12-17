# Building BARKLEY PC V2

Open the root directory in PlatformIO. The supported application environments use the pinned espressif32 6.12.0 / Arduino ESP32 SDK. Keep all S3 builds separate from V1.

| Profile | Purpose |
| --- | --- |
| `barkley_s3` | Main S3 shell, including hardware diagnostics |
| `barkley_s3_release` | Optional shell build without factory diagnostics |
| `image_viewer_s3` | Image viewer |
| `mp3_player_s3` | Music player, I2S speaker |
| `video_player_s3` | Video player |
| `barkley_s3_usb` | Optional UART bring-up test, not part of the public binary release |

For example:

```sh
pio run -e barkley_s3
pio run -e image_viewer_s3
pio run -e mp3_player_s3
pio run -e video_player_s3
```

Use `-t upload` only for the shell, not for SD app profiles. Application builds export a binary plus its SHA256 file under `SD_CARD_S3/apps/`. A new application must have a unique STERN role and the S3 hardware configuration. See `examples/shared_app/` for the shared app integration pattern.

The main firmware always occupies app0 (0x10000). An SD app is verified and installed in app1 (0x410000). Both partitions are 4 MiB. The app must integrate the shared settings, board, power, UI, keyboard and network services. See `include/keypad.h`, `include/input_rev5.h`, `include/system_settings.h` and `include/app_boot.h`; these are shared source, not a resident shell ABI. Fn cycles three modes; Enter is SW21, SW19 is Shift and SW15 is Space. GPIO is the default keyboard scanner. Do not change the hardware pin map for application development.

The hardware in this release must have U21 removed. GPIO16 drives the TFT power switch; it must not drive against the Hall sensor output.

The `web/` source is embedded into flash by `scripts/embed_web.py`. The converter data is kept in `USB_FIRMWARE/converter_assets.bin` for USB flashing; its unmodified upstream WebAssembly distribution and notices are provided under `SD_CARD_S3/web/converter/`.

Asset sources and their generation scripts are retained for reproducibility. Native host tests in `tests/` and `scripts/test_*.py` support regression testing without a physical board. Installing the ESP32-S3 toolchain is necessary for compiling target firmware.

STERN OS 0.8.23-s3 and the three SD applications were built from the supplied source with STERN Display Heavy. The antialiased wheel atlas uses the original TTF in assets/wheel_menu; regenerate it with python scripts/pack_wheel_assets.py. The web page contains the same TTF. Verify the new USB image and applications on actual V2 hardware before publishing or relying on them.

For the separately licensed converter, see [FFmpeg source and licenses](FFMPEG_SOURCE.md).

The shell and all three SD applications use the shared encoder driver in `src/s3_board.cpp` and `include/encoder_decoder.h`. The calibration screen is in the shell and records the edge count in the global `bpc-encoder` NVS namespace; the direction uses the existing system settings. The host test suite covers the decoder, timer model, FIFO and storage. The calibration is experimental; a salvaged encoder showed inconsistent physical readings.
