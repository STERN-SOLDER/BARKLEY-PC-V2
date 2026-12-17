# FFmpeg source and licenses

The video converter runs in the user's browser, in the separately loaded
FFmpeg WebAssembly worker. The ESP32 firmware serves the unchanged JS/WASM
assets; it does not statically link or execute FFmpeg.

| Component | Version | License |
| --- | --- | --- |
| FFmpeg.wasm core | 0.12.10 | GPL-2.0-or-later |
| FFmpeg | 5.1.4 | GPL-enabled configuration |
| FFmpeg.wasm wrapper | 0.12.15 | MIT |

**[Download FFmpeg upstream source and build materials](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/FFmpeg_Core_0.12.10_Source.zip)**

SHA-256: `11f41642de0a0d39b74d25f6a58aa6b69f9be38b4e96aae8d4f250e61201b72c`

This separately downloadable source archive contains the upstream release
[v12.15](https://github.com/ffmpegwasm/ffmpeg.wasm/releases/tag/v12.15) source
(commit `71aa99d37c02a7b4c435275ca9ef50e612f6efa1`), original Dockerfile and build
scripts, FFmpeg 5.1.4, the named external library sources, Emscripten/SDL2 source
and source provenance. The exact distributed core and wrapper match the official
npm tarballs byte for byte; the packed converter flash image matches them too.
The original licenses are included. The root noncommercial license applies only
to independently owned project material; FFmpeg and its dependencies are not
subject to that restriction.

The distributed core's runtime reported FFmpeg 5.1.4 and Emscripten 3.1.40,
with GPL enabled. The release build recipe agrees with those versions and
library flags. All resolved source commits predate publication. Historical
build logs are unavailable, so an independent reproducible build and exact
resolution of mutable upstream references have not been demonstrated. For
legal certainty regarding the complete corresponding source or any later
commercial integration, consult the upstream maintainers or qualified counsel.

See the source archive's README_SOURCE.txt, SOURCE_PROVENANCE.json and
RUNTIME_VERSION.txt for build instructions and verification details.
