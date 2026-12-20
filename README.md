# BARKLEY PC V2 — STERN OS

A custom embedded operating environment for my ESP32-S3 pocket cyberdeck, built inside a Barkleys mint tin.

[![BARKLEY PC V2](assets/STERN%20OS2.png)](https://www.youtube.com/watch?v=jcTlpo0u6W0)

**[Watch the build on YouTube](https://www.youtube.com/watch?v=jcTlpo0u6W0)** · **[Hardware, PCB files and assembly on PCBWay](https://www.pcbway.com/project/shareproject/BARKLEY_PC_V2_ESP32_S3_Pocket_Cyberdeck_Inside_a_Mint_Tin_f1e1f8db.html)** · **[Download and install](#download-the-software)**

This repository is the software home of BARKLEY PC V2. It contains the STERN OS firmware, separately installable applications and the source code.

The hardware design, component list, mechanical limitations and assembly information are documented on PCBWay. This guide covers what to do once the device is assembled.

> [!WARNING]
> **V2 only.** The firmware targets ESP32-S3-WROOM-2-N32R16V (32 MB flash / 16 MB PSRAM). It is incompatible with the original ESP32-based BARKLEY PC V1.
>
> **STERN OS 0.8.23 requires U21 (the Hall-effect sensor) to be removed.** GPIO16 now controls the TFT power switch U1. Do not flash this version with U21 still installed. U1 and R20 must remain; do not bridge the U21 pads. Disconnect battery and USB power before any hardware work.

## Hardware & Assembly Manual

The complete 31-page technical manual includes circuit schematics, PCB layout, power architecture, mechanical design, assembly instructions, firmware installation, and troubleshooting.
**[Download the complete technical manual (PDF)](docs/BARKLEY_PC_V2_Complete_Manual.pdf)**

## Featured in the Media
- **Hackster.io** — [A Cyberdeck in Mint Condition](https://www.hackster.io/news/a-cyberdeck-in-mint-condition-d0155e34863f)

## Built-in features and installable applications

STERN OS has two types of software. The features below are already built into the main firmware. They do not need to be installed as separate applications.

| Built into STERN OS | What it does |
| --- | --- |
| Files | Browse files on the microSD card |
| Terminal | Command-line interface |
| Preference | System settings and hardware controls |
| Wi-Fi transfer | Local browser-based file and application manager |
| Messenger | Direct ESP-NOW communication between compatible devices |
| Deep sleep | Low-power standby |

The keyboard, rotary encoder, display and power management, battery monitor, menu sounds and the browser video converter are also supplied by the shell.

These independent applications must be installed on the microSD card. They are distributed as separate firmware images:

| Installable application | Version | Application file |
| --- | --- | --- |
| Music | 2.4.14-s3 | `mp3_player.bin` |
| Image viewer | 1.1.14-s3 | `images.bin` |
| Video player | 1.0.11-s3 | `video_player.bin` |
| GBA Player (experimental, separate GPL release) | 0.2.20-s3 | `gba_player.bin` |

After installation, the additional apps appear in the main menu. GBA Player is offered separately as an experimental GPL-licensed application, compatible with OS 0.8.23-s3. It is not included in the standard three-app bundle.

## How STERN OS works

STERN OS is not a conventional desktop OS. The main firmware is a graphical launcher and a collection of shared hardware and software services.

Each installable application is itself a complete, independently compiled ESP32-S3 firmware, not an executable running inside the shell. Applications share common source code for the keyboard, graphics, hardware control and compatible system settings.

![Firmware architecture: microSD application files, the permanent shell in app0 and selected application in app1](docs/media/firmware-architecture.png)

- The main STERN OS firmware stays in the internal flash partition `app0`.
- Applications are stored on the microSD card as `.bin` files with matching `.sha256` checksum files.
- When an application is selected, the shell verifies its image and checksum. It installs the selected firmware in the separate `app1` partition (or reuses a matching image already there) and restarts into it.
- When you exit the application, the device restarts into STERN OS. The shell is not running in the background.
- You can install or update individual applications without reflashing the main STERN OS firmware, provided they remain compatible with the installed system and hardware revision.

Only one firmware runs at a time. There is no general-purpose multitasking or security sandbox for applications. Install only firmware you trust.

## Download the software

Download the latest V2 firmware or applications directly below. Previous versions are available in [Releases](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases).

| Download | What it contains |
| --- | --- |
| **[STERN OS — USB firmware](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/BARKLEY_PC_V2_USB_Firmware.zip)** | Main firmware, flashing helper and converter data |
| **[Standard applications — SD card ZIP](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/BARKLEY_PC_V2_All_Apps.zip)** | Copy the extracted `apps` folder to the microSD root |

| Application | Wi-Fi installation (BIN) | Manual SD installation (ZIP) |
| --- | --- | --- |
| Music | [Download BIN](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/mp3_player.bin) | [Download ZIP](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/BARKLEY_PC_V2_Music.zip) |
| Image viewer | [Download BIN](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/images.bin) | [Download ZIP](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/BARKLEY_PC_V2_Images.zip) |
| Video player | [Download BIN](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/video_player.bin) | [Download ZIP](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/latest/download/BARKLEY_PC_V2_Video.zip) |
| GBA Player (experimental) | [Download BIN](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/gba_player.bin) | [Download ZIP](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/BARKLEY_PC_V2_GBA.zip) |

GBA Player is a separately licensed application. [Corresponding GPL source](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/GBA_Player_Source_0.2.20-s3.zip).

For the first installation, download the USB firmware and All Applications ZIPs. **Extract ZIP files before use.** If installing wirelessly, download the individual BIN directly; no extraction or separate checksum is required. Download before joining the cyberdeck's Wi-Fi.

GitHub's automatically generated **Source code (zip)** contains the development project, not the convenient ready-to-install release bundles.

## 1. Install STERN OS over USB

Initial installation and main shell updates require USB. Do not upload the shell through the Applications page.

### Windows — ready-to-flash firmware

1. Install PlatformIO (including the project's ESP32 toolchain and esptool package). A USB data cable is required.
2. Extract `BARKLEY_PC_V2_USB_Firmware.zip` and connect the cyberdeck to the programming USB interface.
3. Close any serial monitor or terminal connected to the board.
4. In the extracted `USB_FIRMWARE` folder, run `FLASH_WINDOWS.cmd`.
   If auto-detection fails, open a command prompt in that folder and specify the port, for example:
   ```bat
   FLASH_WINDOWS.cmd COM4
   rem If the connection is unstable, try a lower upload speed:
   FLASH_WINDOWS.cmd COM4 921600
   ```
5. Wait for flashing to complete and the device to restart. Do not disconnect it during the write.

The default upload speed is 2,000,000 baud. If the USB-to-serial adapter or cable cannot sustain it, pass a lower baud rate to the Windows helper or lower `upload_speed` in `platformio.ini` (for example 921600 or 460800). The helper requires the PlatformIO Python environment and installed esptool. It programs the necessary firmware/partition images and converter data, preserving NVS rather than performing a full flash erase. If the helper cannot find the required toolchain, use the build method below.

### Build and flash from source

Clone or download this repository, open it in PlatformIO and use the V2 environment:

```sh
pio run -e barkley_s3 -t upload
```

The bundled USB image is the newly compiled `barkley_s3` build with the original STERN Display Heavy typeface. This release was build-checked; test it on actual V2 hardware before relying on it. The optional `barkley_s3_release` source profile disables factory diagnostics; a separately compiled release-profile binary is not bundled. Use only the V2 profiles. Do not use V1 firmware or erase the entire flash as a routine update step.

## 2. Prepare the microSD card

Use a microSD card formatted as **FAT32**. An 8, 16 or 32 GB card is a practical starting point. Do not use exFAT or NTFS for this setup. Back up your files first: formatting erases everything on the selected card.

1. Insert the card into a computer with a card reader.
2. Format it as FAT32 if necessary. Make sure you have selected the correct drive.
3. Extract the All Apps archive. It contains an `apps` directory.
4. Copy the `apps` directory to the **root** of the microSD card.
5. Safely eject the card, insert it into the cyberdeck with power off, then turn it on.

The shell creates missing working directories automatically when the card mounts. It does not overwrite existing user files.

Your card should look like this:

```text
microSD/
├── apps/
│   ├── mp3_player.bin
│   ├── mp3_player.sha256
│   ├── images.bin
│   ├── images.sha256
│   ├── video_player.bin
│   └── video_player.sha256
├── music/       # MP3 tracks
├── images/      # compatible RAW / BMP images
├── videos/      # converted AVI videos
└── files/       # general files
```

This shows the main user directories. The OS may create additional working folders. The video converter is included in the USB firmware; a separate converter copy to microSD is not needed for a normal 0.8.23 installation.

## 3. Install or update applications

### Method A — copy to microSD

1. Download the individual app archive or the All Apps archive from Releases.
2. Extract it.
3. With the cyberdeck powered off, remove the microSD card and connect it to your computer.
4. Copy the application's **two matching files** to `/apps/` — both the `.bin` and `.sha256`. For an update, replace both files.
5. Safely eject and reinsert the card. Start STERN OS.

For example, to install Music, copy:

```text
/apps/mp3_player.bin
/apps/mp3_player.sha256
```

Do not copy the ZIP itself, rename just one of the two files, or put the folder inside another `apps` folder. Keep your existing music, videos, images, games and saves.

### Method B — install wirelessly through the web interface

This is the easiest way to add applications after STERN OS is installed, without removing the card.

1. **Download before connecting:** while your computer or phone still has internet access, click the desired **Download BIN** link in the table above. If you downloaded a ZIP instead, extract it first.
2. On the cyberdeck, open **Wi-Fi transfer** from the main menu.
3. Connect your phone or computer to the Wi-Fi network displayed by the cyberdeck (`STERN-XXXX`). Scan the Wi-Fi QR code with a phone or enter the displayed password manually. Stay connected even if the device says the network has no internet.
4. Open **http://192.168.4.1/** in your browser. You can also press Enter on the cyberdeck to switch to the website QR code.
5. Select the **Applications** tab.
6. Choose one or more extracted **`.bin`** application files (not ZIP or SHA files).
7. Click **Save applications**. Wait until each file is verified and saved and the transfer completes.
8. Exit Wi-Fi transfer (Esc/Q in navigation mode). The newly installed application appears in the main menu. Select it and press Enter.

The web interface checks the application and generates the matching checksum file automatically. You only select the BIN in this mode. Use **Applications**, not the generic Files tab, for installation. The web panel runs locally on your cyberdeck; it is not a GitHub page or an internet service.

You can also use the panel's Files, Music, Photos, Video converter and Preference tabs to manage content and settings. The **Applications** tab can delete installed applications. Deleting an application does not delete your media or game saves.

## 4. Keyboard and controls

BARKLEY PC V2 has 23 physical keyboard keys and a rotary encoder. To fit a full English alphabet, numbers and symbols onto this compact keyboard, STERN OS uses three persistent input layers.

Tap **Fn** once to cycle **1 → 2 → 3 → 1**. The number in the top status bar shows the active layer. You do not have to hold Fn.

### Mode 1 — Default / ABC

![Default layer, basic letters and navigation](docs/media/keyboard-mode-1.png)

In text fields, type the main letters. Hold Shift for uppercase. In navigation screens, Q acts as Esc and S/X/Z/C provide directional navigation. SW20 is Backspace; Ctrl + SW20 types Y (hold Shift as well for uppercase Y).

### Mode 2 — Additional letters and control keys

![Alternate alphabet and navigation layer](docs/media/keyboard-mode-2.png)

Use this layer for the remaining letters and explicit Esc, Tab and arrow keys.

### Mode 3 — Numbers and symbols

![Numbers, punctuation and Shift symbols](docs/media/keyboard-mode-3.png)

Tap a key to type its main character. Hold Shift to type the smaller character shown in its top-right corner.

### General controls

| Control | Typical action |
| --- | --- |
| Rotary encoder | Move through lists; some apps use it for other actions |
| S / X | Up / down in shell lists (all three layers) |
| Z / C | Left / right in navigation contexts |
| Enter (SW21) | Select or confirm |
| Esc | Back or exit, depending on the current application |
| Ctrl / Shift / Space | Modifier or space key in every layer |
| Fn | Switch keyboard layer |

The shell includes a visual guide and keyboard test under **Preference → Controls → Keyboard**. For normal use, keep the default GPIO keyboard scanner. Do not switch to FIFO unless you know how to recover the keyboard through the serial console.

### Encoder calibration

If your encoder counts too many or too few menu steps, open **Preference → Controls → Encoder calibration** using the keyboard.

1. Press Enter to start and rotate exactly 10 physical detents clockwise. Stop at a detent and press Enter.
2. Rotate 10 detents counterclockwise. Press Enter again.
3. Check the preview counter: one detent should produce one step. S/X selects 1, 2 or 4 signal edges per step manually; Z/C reverses the direction.
4. Press Enter to save or Esc to cancel. The saved sensitivity and direction are shared by the bundled applications.

The encoder driver uses background sampling and buffers navigation events. Calibration is experimental and cannot correct faulty wiring, intermittent mechanical contacts or all missed transitions. If calibration reports inconsistent readings, check the hardware before saving. You can always navigate with S/X. Encoder sound and vibration remain enabled according to normal system settings.

The four buttons on the display module have app-dependent functions. FPC4 toggles the big TFT's power on the U21-removed hardware; three separate Space presses within 1.2 seconds can wake the TFT again. The display starts on at boot.

## 5. Applications and practical limitations

The 0.8.23 software bundle contains these independently installable apps:

| Application | Version | What it can do |
| --- | --- | --- |
| Music | 2.4.14-s3 | Play local MP3 tracks through the built-in speaker; track information and controls on the secondary OLED |
| Image viewer | 1.1.14-s3 | Display compatible images from the microSD card |
| Video player | 1.0.11-s3 | Play converted AVI videos with sound |

### Music

Put local MP3 files in `/music/` or upload them through the **Music** tab. For this ESP32-S3 release, the MP3 player uses the built-in I2S speaker rather than Classic Bluetooth A2DP headphones.

In Music, you can turn off the main display and continue playback using the secondary OLED and display-module buttons.

### Images

The viewer supports 320 × 240 RGB565 RAW files and compatible 320 × 240 24-bit BMP files. The easiest way to prepare images is through the **Photos** tab in the web interface: select a photo, choose fit/crop and the output format, then send it to the device.

### Video

Open **Video converter** in the web interface, select a video on your computer or phone, convert it and send the result to the cyberdeck. The player uses AVI with MJPEG video and compatible PCM audio, not arbitrary MP4 files.

Conversion runs in the browser, not on the ESP32-S3. Actual playback performance depends on resolution, compression, frame rate and card speed. Try a lower frame rate when a video is too demanding.

### GBA emulation — experimental
GBA Player 0.2.20-s3 uses gpSP and the Xtensa Dynarec backend. Install it as an independent app from the download table above. Put your own uncompressed `.gba` files in `/roms/gba/`. The app preserves saves in `/saves/gba/`. No commercial ROMs or proprietary BIOS files are supplied.
- The application opens its game list after scanning microSD. Select a game and press Enter to launch it.
- Select a ROM in **GBA Games** and press F to add it to **Favorites**. A star marks a favorite. Open Favorites from the rotating game list or pause menu, and press F to remove a favorite with a Yes/No confirmation. This cannot delete ROMs or game saves. Favorites are stored under `/saves/gba/favorites/` on the microSD.
- **Controls** opens the in-app keyboard diagram from the game list or pause menu. **Key vibration ON/OFF** in the pause menu controls only the GBA Player's button feedback, leaving the main OS preference and encoder feedback unchanged. The system-wide haptic and energy-saving gates still apply.
- I recommend disabling sound in the pause menu (**Sound OFF (fast)**) for better performance. Speed and compatibility vary by game.
- S/X/Z/C are the directional controls. Enter, Space or F is A. Shift is B. E/R are L/R; Tab/Ctrl are Start/Select. Esc opens the pause menu.
- The previous 0.2.18-s3 build launched games on the author’s device. This update fixes the initial menu drawing/input sequence; hardware validation of the changed startup is pending.
![GBA Player keyboard and controls](docs/media/gba-keyboard.svg)

- The separately provided source package uses its own GPL licensing. The main STERN OS and other applications retain the project license.

The metal tin may reduce wireless range. This is an experimental microcontroller project, and some software features are still being developed. This is not a Linux PC, phone or replacement for a modern computer.

## 6. Source code and development

This project uses PlatformIO. The source tree includes the shared keyboard system, hardware drivers, UI, services, applications and the browser-based panel.

| Directory / file | Purpose |
| --- | --- |
| `src/` | Shell and shared system source |
| `src/apps/` | Application source |
| `include/` | Hardware and shared interfaces |
| `lib/` | Libraries and their license information |
| `web/` | Local web transfer panel and video converter interface |
| `USB_FIRMWARE/` | Flash-ready STERN OS firmware and helper |
| `SD_CARD_S3/apps/` | Ready-to-install S3 applications and checksums |
| `platformio.ini` | Build environments |
| `examples/shared_app/` | Starting point for your own compatible app |

Build a compatible application using its PlatformIO profile; the project's export process generates the BIN and matching checksum for microSD. See [development and build notes](docs/DEVELOPMENT.md) for the supported profiles.

Please read [third-party notices](THIRD_PARTY_NOTICES.md) and the licenses included with the individual libraries. Do not assume that V1 applications or binaries for other ESP32 hardware will be compatible.

## Troubleshooting

- **No applications in the menu:** check FAT32, that the files are in the root `/apps` directory and that each BIN has its matching SHA file. Reinsert the card with the device powered off and restart.
- **App upload refused:** extract the ZIP, select the S3 BIN in Applications and confirm the app is compatible with this shell/hardware version.
- **Web page does not open:** join the cyberdeck's own Wi-Fi network first, then open the HTTP address above. It does not require an internet connection.
- **No sound:** make sure 5V peripherals are ON, Energy saving is OFF, and the volume is not muted.
- **Encoder inconsistent or skips steps:** use the calibration screen, then inspect the common contact, A/B connections and encoder hardware if counts remain inconsistent. If the device reboots on rotation, you can temporarily send `encoder sound off` and `encoder haptic off` through the serial console to isolate feedback.
- **Keyboard not responding:** use the GPIO scanner; the serial-console recovery command is `keypad gpio`. Check the hardware assembly and diode orientation as documented on PCBWay.

## Hardware and support

You can order the PCBs, and arrange 3D printing, through the manufacturing partner. For the board, BOM and assembly information, visit the [BARKLEY PC V2 project on PCBWay](https://www.pcbway.com/project/shareproject/BARKLEY_PC_V2_ESP32_S3_Pocket_Cyberdeck_Inside_a_Mint_Tin_f1e1f8db.html).

If you have built the device or want to propose improvements, share your feedback via GitHub Issues or the [STERN SOLDER YouTube channel](https://www.youtube.com/@STERN_SOLDER).

If you would like to support the development of STERN OS and my future projects, you can [support STERN SOLDER on Buy Me a Coffee](https://buymeacoffee.com/stern_solder).

Thank you for supporting the project.

<sub>License: [Noncommercial project license](LICENSE). Personal use and noncommercial modifications are welcome; commercial use requires prior written permission. [Third-party notices](THIRD_PARTY_NOTICES.md) , [FFmpeg source](docs/FFMPEG_SOURCE.md), and the separately licensed [GBA Player source](https://github.com/STERN-SOLDER/BARKLEY-PC-V2/releases/download/v0.8.23-s3/GBA_Player_Source_0.2.20-s3.zip) apply independently.</sub>
