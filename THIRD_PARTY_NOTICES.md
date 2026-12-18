# Third-party software and assets

STERN OS contains third-party components. Their original license files and attribution headers are retained. The project does not assign or replace their licenses.

- TFT_eSPI, Adafruit BusIO, Adafruit GFX Library, Adafruit SSD1306, Adafruit TCA8418, Adafruit SH110X and QRCode: see the respective folders in `lib/`.
- minimp3, commit ea99364f61c14656440e8d77e9c233ccf3124633: CC0 1.0, see `lib/minimp3/LICENSE` and provenance.
- The browser converter uses unchanged FFmpeg WebAssembly core 0.12.10 and wrapper 0.12.15. See `SD_CARD_S3/web/converter/SOURCE.txt`, `GPL-2.0.txt`, `WRAPPER-LICENSE` and `provenance.json`.
- DejaVu font notice: `assets/keyboard_guide/DejaVu-LICENSE.txt`. The original STERN Display Heavy typeface is supplied by the project owner and covered by the project license.
- The test-only stb_image header retains its original notices.
- The shell menu derives from the author's [original BARKLEY PC V1 repository](https://github.com/STERN-SOLDER/STERN_OS-FOR-CYBERDECK---BARKLEYS-POCKET-TIN-) (src/menu.cpp and menu.h at commit d4a9a2da08343c1a03b720cf7bf30ff54167a90f).

The three standard SD applications are Music, Image viewer and Video player. The experimental GBA Player 0.2.20-s3 is distributed separately under GPLv2; its corresponding source (including gpSP, the open replacement BIOS, the Xtensa backend, common code used by that firmware, and retained upstream notices) is available as [GBA Player source](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/GBA_Player_Source_0.2.20-s3.zip). No noncommercial restrictions apply to that separately licensed GBA firmware/source package. The main shell and other application releases retain their existing licenses.

The root LICENSE applies solely to project-owner material. FFmpeg and its
upstream dependencies retain their own terms; no noncommercial condition
is imposed on those independently licensed components. The separately available [FFmpeg source and build materials](docs/FFMPEG_SOURCE.md) accompany the exact upstream binaries. The source provenance documents the pinned references and verification limits.
