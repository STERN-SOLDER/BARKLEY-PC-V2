#include "messenger.h"
#include "shell_sounds.h"
#include "shared_audio.h"
#include "display_transfer.h"
#include "hardware_config.h"
#include "target_config.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#include "encoder_decoder.h"
#include "status_led.h"
#include "s3_diagnostics.h"
#include "hardware_test.h"
#include "charging_icon.h"
#include "sleep_service.h"
#include "system_settings.h"
#include "sleep_stats.h"
#include "battery_app.h"
#include "network_app.h"
#include "network_service.h"
#include "stern_logo.h"
#include "menu_wordmark.h"
#include "wheel_menu.h"
#include "preference_groups.h"
#include "keyboard_guide.h"
#include "keyboard_test.h"
#include "music_launch.h"
#include "video_launch.h"
#endif
#include <Arduino.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "hardware.h"
#include "hardware_config.h"
#include "target_config.h"
#include "keypad.h"
#include "boot_animation.h"
#include "ui_motion.h"
#include "ui_theme.h"
#include "menu.h"
#include "app_loader.h"
#include "clock_service.h"
#include "transfer.h"
#include "sd_apps.h"
#include "sd_store.h"
#include "shell_console.h"
#include "matrix_probe.h"
#include <Wire.h>

                                                                    
                                                                                
namespace {
constexpr const char* VERSION = BPC_SHELL_VERSION;
constexpr int BODY_TOP = 23;
constexpr int FOOTER_TOP = 222;
constexpr size_t HISTORY_LINES = 12;
constexpr size_t LINE_CHARS = 49;
constexpr size_t COMMAND_CHARS = 32;
constexpr int MAX_FILES = 32;

enum class Screen : uint8_t { Home, Terminal, App, Files, Settings, Info, Keyboard, Commands, Transfer, SDApp, Power, Diagnostics, HardwareTest, DeepSleep, Network, KeyboardMenu, KeyboardGuide, KeyboardConfirm, Messenger, EncoderCalibration };
struct MenuItem { const char* label; const char* filename; };
const MenuItem menuItems[] = {
    {"NES emulator", "/apps/nes.bin"},
    {"Text editor", "/apps/editor.bin"},
    {"Game of Life", "/apps/life.bin"},
    {"Dino", "/apps/dino.bin"},
    {"Donut", "/apps/donut.bin"},
    {"Image viewer", "/apps/images.bin"},
    {"Files", nullptr}, {"Preference", nullptr},
    {"System info", nullptr}
#if !CONFIG_IDF_TARGET_ESP32S3
    , {"Keyboard test", nullptr}
#endif
};
constexpr int MENU_COUNT = sizeof(menuItems) / sizeof(menuItems[0]);
constexpr int SD_APP_COUNT = 6;

Screen screen = Screen::Commands;
#if CONFIG_IDF_TARGET_ESP32S3
ClassicList::State homeWheel,settingsWheel,filesWheel,keyboardWheel,keyboardConfirmWheel;
KeyboardBackend::Mode pendingKeyboardMode=KeyboardBackend::Mode::GPIO;
char keyboardNotice[64]={};
int& selected=homeWheel.cursor;int& settingsIndex=settingsWheel.cursor;
#else
int selected = 0;int settingsIndex = 0;
#endif
#if CONFIG_IDF_TARGET_ESP32S3
int settingsGroup = -1;
#endif

uint32_t appliedSettingsRevision=UINT32_MAX;char preferenceNotice[55]={};
uint8_t theme = 0;
uint8_t menuTextSize = 1;
bool bootAnimation = true;
uint16_t muted = 0x9300;                                              
uint16_t bright = 0xFE60;                           
Preferences preferences;
bool preferencesOK = false;
bool dirty = true;
bool pageFresh = true;
ListMotion homeMotion, filesMotion;
uint32_t lastAnimationFrame = 0;
constexpr uint32_t FRAME_MS = 30;                                           
constexpr int CANVAS_WIDTH = 318, CANVAS_HEIGHT = 144;
                                                                             
TFT_eSprite canvas(&tft);
bool canvasReady = false;
uint32_t historyRevision = 0, paintedHistoryRevision = UINT32_MAX;
int cursorDrawnX = -1;
bool cursorDrawnOn = false;
uint64_t uptimeMs = 0;
uint32_t previousMillis = 0;
uint64_t displayedSecond = UINT64_MAX;
uint32_t lastKeyPoll = 0;
uint32_t lastOledDraw = 0;
uint32_t lastRepeat = 0;
KeyCode repeatKey = KEY_NONE;
char lastKeyName[20] = "READY";
bool oledDirty = true;
bool preferenceDetail=false;
#if CONFIG_IDF_TARGET_ESP32S3
bool shellReady=false, displayVisible=false;
unsigned diagnosticPage=0;
uint8_t calStage=0,calMode=2;
bool calReverse=false,calAuto=false,calChoice=false;
S3Board::EncoderStatus calBase{};
EncoderCalibration::Reading calCW{},calCCW{};
uint32_t calLastDraw=0;
char calNotice[50]={};
EncoderCalibration::Reading calReading(const S3Board::EncoderStatus& s){return {s.rawPlus,s.rawMinus,s.invalid,s.edgesA,s.edgesB};}
EncoderCalibration::Reading calDelta(const S3Board::EncoderStatus& s){return EncoderCalibration::difference(calReading(s),calReading(calBase));}

#endif
char history[HISTORY_LINES][LINE_CHARS + 1] = {};
size_t historyCount = 0;
char command[COMMAND_CHARS + 1] = {};
size_t commandLength = 0;
#if CONFIG_IDF_TARGET_ESP32S3
size_t commandPosition = 0;
#endif
constexpr size_t SERIAL_CHARS=95;
char serialCommand[SERIAL_CHARS + 1] = {};
size_t serialLength = 0;
String fileNames[MAX_FILES];
uint32_t fileSizes[MAX_FILES] = {};
int fileCount = 0;
#if CONFIG_IDF_TARGET_ESP32S3
int& selectedFile=filesWheel.cursor;
#else
int selectedFile = 0;
#endif
bool filesLimited = false;
bool fileDetail = false;
bool rootOpenOK = false;
char imageLaunchError[104] = {};
char currentAppId[25]={}, currentAppRole[32]={}, currentAppLabel[27]={};

using UITheme::themes;
constexpr uint8_t THEME_COUNT = UITheme::COUNT;
const char* const screenNames[] = {
    "MENU", "TERMINAL", "APPLICATION", "FILES", "PREFERENCE", "SYSTEM", "KEY TEST", "MENU", "WI-FI LINK", "SD APP", "POWER", "DIAGNOSTICS", "HW TEST", "DEEP SLEEP", "WI-FI", "KEYBOARD", "KEY GUIDE", "INPUT MODE", "MESSENGER", "ENCODER CAL"
};

void setPalette() {
    if (theme >= THEME_COUNT) theme = 0;
    muted = themes[theme].dim;
    bright = themes[theme].light;
}

void loadSettings() {
#if CONFIG_IDF_TARGET_ESP32S3
 const auto& c=SystemSettings::get();theme=c.theme;menuTextSize=c.menuSize;bootAnimation=c.splash;appliedSettingsRevision=SystemSettings::revision();setPalette();
#else
 preferencesOK=preferences.begin("stern-shell",false);if(preferencesOK){theme=preferences.getUChar("theme",0);menuTextSize=preferences.getUChar("menusize",1);bootAnimation=preferences.getBool("splash",true);}if(theme>=THEME_COUNT)theme=0;if(menuTextSize<1||menuTextSize>2)menuTextSize=1;setPalette();
#endif
}
void saveSettings() {
#if !CONFIG_IDF_TARGET_ESP32S3
 if(!preferencesOK)return;preferences.putUChar("theme",theme);preferences.putUChar("menusize",menuTextSize);preferences.putBool("splash",bootAnimation);
#endif
}

void text(int x, int y, const char* value, uint16_t color, uint8_t size = 1,
          uint16_t background = TFT_BLACK) {
    tft.setTextFont(1);
    tft.setTextSize(size);
    tft.setTextColor(color, background);
    tft.setCursor(x, y);
    tft.print(value);
}

void prepareCanvas() {
#if CONFIG_IDF_TARGET_ESP32S3
    WheelMenu::begin();
#endif
    canvas.setColorDepth(4);
    canvasReady = canvas.createSprite(CANVAS_WIDTH, CANVAS_HEIGHT) != nullptr;
    if (canvasReady) {
        canvas.setTextWrap(false, false);
        canvas.setPaletteColor(0, TFT_BLACK);
        canvas.setPaletteColor(1, bright);
        canvas.setPaletteColor(2, muted);
        canvas.setPaletteColor(3, 0x07E0);
    }
    Serial.printf("UI: %s, 140 ms scroll, frame interval %u ms\n",
                  canvasReady ? "4-bit region buffer ready" : "direct drawing fallback", FRAME_MS);
}

void beginCanvas() {
    canvas.resetViewport();
    canvas.setPaletteColor(1, bright);
    canvas.setPaletteColor(2, muted);
    canvas.fillSprite(0);
}

void canvasText(int x, int y, const char* value, uint8_t colour = 1,
                uint8_t size = 1, uint8_t background = 0) {
    canvas.setTextFont(1);
    canvas.setTextSize(size);
    canvas.setTextColor(colour, background);
    canvas.setCursor(x, y);
    canvas.print(value);
}

void presentCanvas(int y, int height) {
    canvas.resetViewport();
    DisplayTransfer::push(canvas,1,y,0,0,CANVAS_WIDTH,height);
}

void frame() { tft.drawRect(0, 0, 320, 240, muted); }

void footer(const char* hint) {
    tft.fillRect(1, FOOTER_TOP, 318, 17, TFT_BLACK);
    tft.drawFastHLine(1, FOOTER_TOP, 318, muted);
    char shortHint[40];strlcpy(shortHint,hint,sizeof(shortHint));text(7,228,shortHint,muted);
    SystemUI::invalidate();
    frame();
}

#if CONFIG_IDF_TARGET_ESP32S3
template<class G> void batteryIcon(G& g, int x, int y, int w, int h, uint16_t fg) {
    const auto& p = S3Board::power();
    g.drawRect(x, y, w, h, fg);
    g.fillRect(x+w, y+h/3, 2, h/3, fg);
    if (p.state == S3Board::BatteryState::Valid) {
        const int fill = (w-4) * p.percent / 100;
        if (fill) g.fillRect(x+2, y+2, fill, h-4, fg);
    } else {
        g.drawLine(x+3, y+2, x+w-4, y+h-3, fg);
        g.drawLine(x+w-4, y+2, x+3, y+h-3, fg);
    }
}
const char* powerTag() {
    const auto& p = S3Board::power();
    if (p.state != S3Board::BatteryState::Valid) return "";
    if (p.chargerValid && p.full) return "FULL";
    if (p.chargerValid && p.charging) return "CHG";
    if (S3Board::batteryCritical()) return "LOW!";
    if (S3Board::batteryLow()) return "LOW";
    return "";
}

#endif

#if CONFIG_IDF_TARGET_ESP32S3
const char* inputTag() {
    if(!Keypad.ready())return "KEY:--";
    switch(Keypad.inputMode()){
    case BPCInput::Mode::Letters:return "K:LET";
    case BPCInput::Mode::Numbers:return "K:123";
    default:return "K:DEF";
    }
}
#endif
void header() {
#if CONFIG_IDF_TARGET_ESP32S3
 SystemUI::theme(bright);SystemUI::poll();
#else

    char clockText[12];
    ClockService::text(clockText, sizeof(clockText));
    if (canvasReady) {
        beginCanvas();
        canvasText(7, 6, "STERN OS");
        canvasText(80, 6, sdCardOK ? "SD:OK" : "SD:--", 2);
        #if CONFIG_IDF_TARGET_ESP32S3
        canvasText(122, 6, inputTag(), 2);
#else
        canvasText(122, 6, Keypad.ready() ? "KEY:OK" : "KEY:--", 2);
#endif
#if CONFIG_IDF_TARGET_ESP32S3
                                                             
#else
        canvasText(170, 6, oledOK ? "OLED:OK" : "OLED:--", 2);
#endif
        canvasText(260, 6, clockText);
        presentCanvas(1, 20);
    } else {
                                                                            
        text(8, 7, "STERN OS", bright);
        text(81, 7, sdCardOK ? "SD:OK" : "SD:--", muted);
        #if CONFIG_IDF_TARGET_ESP32S3
        text(123, 7, inputTag(), muted);
#else
        text(123, 7, Keypad.ready() ? "KEY:OK" : "KEY:--", muted);
#endif
#if CONFIG_IDF_TARGET_ESP32S3
        tft.fillRect(170, 5, 84, 11, TFT_BLACK);
                                                             
#else
        text(171, 7, oledOK ? "OLED:OK" : "OLED:--", muted);
#endif
        text(261, 7, clockText, bright);
    }
    tft.drawFastHLine(1, 21, 318, muted);
    frame();
    SystemUI::theme(bright);SystemUI::invalidate();SystemUI::poll();
#endif
}

void banner() {
#if CONFIG_IDF_TARGET_ESP32S3
    tft.fillRect(1,23,318,42,TFT_BLACK);
    MenuWordmark::draw(tft,bright);
#else
                                                                           
    const char* lines[] = {
        "   ___  ___   ___  __ ____   ______  __  ___  _____",
        "  / _ )/ _ | / _ \\/ //_/ /  / __/\\ \\/ / / _ \\/ ___/",
        " / _  / __ |/ , _/ ,< / /__/ _/   \\  / / ___/ /__  ",
        "/____/_/ |_/_/|_/_/|_/____/___/   /_/ /_/   \\___/  "
    };
    for (int i = 0; i < 4; ++i) text(10, 28 + i * 8, lines[i], muted);
#endif
}

void logLine(const char* value) {
    if (historyCount == HISTORY_LINES) {
        memmove(history[0], history[1], (HISTORY_LINES - 1) * sizeof(history[0]));
        --historyCount;
    }
    strlcpy(history[historyCount++], value, sizeof(history[0]));
    ++historyRevision;
    Serial.println(value);
}

void logValue(const char* label, uint32_t value) {
    char line[LINE_CHARS + 1];
    snprintf(line, sizeof(line), "%s%lu", label, (unsigned long)value);
    logLine(line);
}

void go(Screen next) {
    if (screen == Screen::Messenger && next != screen) {
        Messenger::close();
        prepareCanvas();
        tft.fillScreen(TFT_BLACK);
        header();
    }
#if CONFIG_IDF_TARGET_ESP32S3
    WheelMenu::leave();
    if(next==Screen::App||next==Screen::SDApp||next==Screen::DeepSleep||next==Screen::HardwareTest||next==Screen::EncoderCalibration)ShellSounds::stop();
    if(next==Screen::Commands)preferenceDetail=false;
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    if(next==Screen::App||next==Screen::SDApp||next==Screen::DeepSleep)S3Board::cancelMenuHaptic();
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    if(next==Screen::Settings&&!preferenceDetail&&screen!=Screen::Settings&&screen!=Screen::Power&&screen!=Screen::Network&&screen!=Screen::HardwareTest&&screen!=Screen::KeyboardMenu&&screen!=Screen::EncoderCalibration){settingsGroup=-1;settingsIndex=0;}
#endif
    const bool leavingTransfer = screen == Screen::Transfer && next != screen;
    if (leavingTransfer) {
        Transfer::stop(); SDApps::scan();
        prepareCanvas(); tft.fillScreen(TFT_BLACK);
    }
                                                                             
    if (next == Screen::Home) next = Screen::Commands;
    if (next == Screen::Commands && screen != next) CommandMenu::resume(millis());
    if (screen != next || pageFresh) {
        tft.fillRect(1, BODY_TOP, 318, FOOTER_TOP - BODY_TOP, TFT_BLACK);
        pageFresh = true;
    }
#if CONFIG_IDF_TARGET_ESP32S3
    if(screen==Screen::EncoderCalibration&&next!=screen)S3Board::encoderCapture(false);
    if(next==Screen::EncoderCalibration&&screen!=next){
        S3Board::encoderCapture(true);calStage=0;calMode=S3Board::encoderMode();
        calReverse=SystemSettings::encoderReversed();calAuto=calChoice=false;
        calCW={};calCCW={};calNotice[0]=0;calBase=S3Board::encoderStatus();
    }
    if(screen==Screen::KeyboardGuide&&next!=Screen::KeyboardGuide)KeyboardGuide::close();
    if(next==Screen::KeyboardGuide&&screen!=Screen::KeyboardGuide)KeyboardGuide::begin();
    if(screen==Screen::Keyboard&&next!=Screen::Keyboard)KeyboardTest::close();
    if(next==Screen::Keyboard&&screen!=Screen::Keyboard)KeyboardTest::begin(bright,muted);
    if(next==Screen::KeyboardMenu&&screen!=Screen::KeyboardGuide&&screen!=Screen::Keyboard&&screen!=Screen::KeyboardConfirm){keyboardWheel.reset();keyboardNotice[0]=0;}
    if(next==Screen::KeyboardConfirm)keyboardConfirmWheel.reset(0);
    if(screen==Screen::Network&&next!=Screen::Network)NetworkApp::close();
    if(next==Screen::Network&&screen!=Screen::Network)NetworkApp::begin(bright,muted);
    if(screen==Screen::Power&&next!=Screen::Power)BatteryApp::close();
    if(next==Screen::Power&&screen!=Screen::Power)BatteryApp::begin(bright,muted);
    if(screen==Screen::HardwareTest&&next!=Screen::HardwareTest)HardwareTest::close();
    if(screen==Screen::DeepSleep&&next!=Screen::DeepSleep)SleepService::cancel();
#endif
    screen = next;
#if CONFIG_IDF_TARGET_ESP32S3
    if(next==Screen::Settings)settingsWheel.reset(settingsIndex);
    if(next==Screen::Files)filesWheel.reset(selectedFile);
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    Keypad.setInputContext(next==Screen::Terminal?BPCInput::Context::Text:BPCInput::Context::Default);
#endif
    if (leavingTransfer) header();
    repeatKey = KEY_NONE;
    cursorDrawnX = -1;
    dirty = oledDirty = true;
}

void refreshPage() {
#if CONFIG_IDF_TARGET_ESP32S3
    if(screen==Screen::Commands||screen==Screen::Settings||(screen==Screen::Files&&!fileDetail)){if(screen==Screen::Settings)settingsWheel.reset(settingsIndex);pageFresh=dirty=true;return;}
    if(screen==Screen::Settings)settingsWheel.reset(settingsIndex);
#endif
    pageFresh = true;
    tft.fillRect(1, BODY_TOP, 318, FOOTER_TOP - BODY_TOP, TFT_BLACK);
    dirty = true;
}

void title(const char* value) {
    text(10, 32, value, bright, 2);
    tft.drawFastHLine(10, 54, 300, muted);
}

void drawList(bool files) {
#if CONFIG_IDF_TARGET_ESP32S3
auto& state=files?filesWheel:homeWheel;
 WheelMenu::draw(state,files?fileCount:MENU_COUNT,[&](int i){return files?fileNames[i].c_str():menuItems[i].label;},bright,menuTextSize,0,24,320,216,files?"FILES / MICROSD":"");
#else

    const int rowHeight = 13 * menuTextSize;
    const int height = files ? 13 : rowHeight;
    const int visible = 130 / height;
    const int count = files ? fileCount : MENU_COUNT;
    const int choice = files ? selectedFile : selected;
    ListMotion& motion = files ? filesMotion : homeMotion;
    if (pageFresh || !canvasReady) motion.reset(choice, height, visible);
    else motion.target(choice, height, visible, millis());
    motion.sample(millis());
    const int scroll = (motion.offset + 128) / 256;
    const int bar = (motion.focus + 128) / 256 - scroll;
    if (canvasReady) {
        beginCanvas();
                                                                            
                                                                            
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 1) {
                const int top = max(0, bar), bottom = min(130, bar + height);
                if (bottom <= top) break;
                canvas.setViewport(7, top, 304, bottom - top, false);
                canvas.fillRect(7, top, 304, bottom - top, 1);
            }
            const int first = max(0, scroll / height);
            for (int index = first; index < count; ++index) {
                const int y = index * height - scroll;
                if (y >= 130) break;
                if (y + height <= 0) continue;
                const uint8_t fg = pass ? 0 : 1, bg = pass ? 1 : 0;
                if (files) {
                    char label[49];
                    strlcpy(label, fileNames[index].c_str(), sizeof(label));
                    if (fileNames[index].length() > 48) strlcpy(label + 45, "...", 4);
                    canvasText(11, y + 3, label, fg, 1, bg);
                } else {
                    canvasText(11, y + (height - 8 * menuTextSize) / 2,
                               menuItems[index].label, fg, menuTextSize, bg);
                    canvasText(266, y + (height - 8) / 2,
                               index == 5 ? "START" : index < SD_APP_COUNT ? "LATER" : "OPEN", fg, 1, bg);
                }
            }
        }
        presentCanvas(79, 130);
    } else {
                                                                               
        const int first = scroll / height;
        for (int row = 0; row < visible; ++row) {
            const int index = first + row, y = 79 + row * height;
            const bool active = index == choice;
            const uint16_t bg = active ? bright : TFT_BLACK;
            tft.fillRect(8, y, 304, height, bg);
            if (index >= count) continue;
            if (files) {
                char label[49]; strlcpy(label, fileNames[index].c_str(), sizeof(label));
                text(12, y + 3, label, active ? TFT_BLACK : bright, 1, bg);
            } else {
                text(12, y + (height - 8 * menuTextSize) / 2,
                     menuItems[index].label, active ? TFT_BLACK : bright, menuTextSize, bg);
                text(267, y + (height - 8) / 2, index == 5 ? "START" : index < SD_APP_COUNT ? "LATER" : "OPEN",
                     active ? TFT_BLACK : bright, 1, bg);
            }
        }
    }

#endif
}

void drawHome() {
#if CONFIG_IDF_TARGET_ESP32S3
WheelMenu::draw(homeWheel,MENU_COUNT,[](int i){return menuItems[i].label;},bright,menuTextSize);
#else

    if (pageFresh) {
        banner();
        text(10, 65, "APPLICATIONS", muted);
        footer("S/X move  ENTER open");
    }
    char counter[16];
    snprintf(counter, sizeof(counter), "%02d / %02d", selected + 1, MENU_COUNT);
    text(320-10-int(strlen(counter))*6, 65, counter, muted);
    drawList(false);

#endif
}

void drawCommandMenu() {
#if CONFIG_IDF_TARGET_ESP32S3
CommandMenu::draw(tft,canvasReady?&canvas:nullptr,bright,muted,menuTextSize);
#else

    if (pageFresh) {
        banner();
#if !CONFIG_IDF_TARGET_ESP32S3
        text(10, 65, "MAIN MENU", muted);
#endif
        footer("S/X move  ENTER open");
    }
    char counter[16];
    snprintf(counter, sizeof(counter), "%02d / %02d", CommandMenu::selectedIndex() + 1, CommandMenu::count());
    text(320-10-int(strlen(counter))*6, 65, counter, muted);
    CommandMenu::draw(tft, canvasReady ? &canvas : nullptr, bright, muted, menuTextSize);

#endif
}

void drawTerminal() {
    const bool all = pageFresh || paintedHistoryRevision != historyRevision;
    if (pageFresh) {
        banner();
        text(10, 65, "TERMINAL / COMMAND LINE", muted);
        #if CONFIG_IDF_TARGET_ESP32S3
        footer("FN mode  LETTERS:Q/A ESC/TAB  CTRL+Y:Y");
#else
        footer("ENTER command  TAB/ESC menu");
#endif
    }
    const int top = all ? 77 : 205;
    if (canvasReady) {
        beginCanvas();
        if (all) for (size_t i = 0; i < historyCount; ++i)
            canvasText(9, 78 + i * 10 - top, history[i], 2);
        canvasText(9, 207 - top, "barkleys_pc:> ");
        canvasText(93, 207 - top, command);
        presentCanvas(top, 219 - top);
    } else {
        tft.fillRect(8, top, 304, 219 - top, TFT_BLACK);
        if (all) for (size_t i = 0; i < historyCount; ++i)
            text(10, 78 + i * 10, history[i], muted);
        text(10, 207, "barkleys_pc:> ", bright);
        text(94, 207, command, bright);
    }
    paintedHistoryRevision = historyRevision;
    cursorDrawnX = -1;
}

void drawApp() {
    title(menuItems[selected].label);
    if (selected == 5) {
        text(12, 74, "SD application / RAW + BMP / 320x240", bright);
        text(12, 96, "/apps/images.bin + images.sha256", muted);
        text(12, 113, "Pictures: /images/*.raw or *.bmp", muted);
        if (imageLaunchError[0]) {
            for (int row = 0; row < 3 && row * 48 < int(strlen(imageLaunchError)); ++row) {
                char line[49]; strlcpy(line, imageLaunchError + row * 48, sizeof(line));
                text(12, 146 + row * 13, line, bright);
            }
        } else text(12, 151, "Preparing application...", bright);
        footer("ENTER retry  ESC back");
        return;
    }
    text(12, 74, "Application will be added next.", bright);
    text(12, 94, "This build checks the shell appearance.", muted);
    text(12, 116, "Planned location on microSD:", muted);
    text(12, 133, menuItems[selected].filename, bright);
    text(12, 165, "No application firmware is written", muted);
    text(12, 179, "to flash in this preview.", muted);
    footer("ESC back");
}

void scanFiles() {
    for (auto& name : fileNames) name = "";
    fileCount = selectedFile = 0;
    filesLimited = fileDetail = rootOpenOK = false;
    if (!sdCardOK) return;
    File root = SD.open("/");
    if (!root || !root.isDirectory()) return;
    rootOpenOK = true;
    File file = root.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            if (fileCount == MAX_FILES) {
                filesLimited = true;
                file.close();
                break;
            }
            fileNames[fileCount] = file.name();
            fileSizes[fileCount] = file.size();
            ++fileCount;
        }
        file.close();
        file = root.openNextFile();
        delay(1);
    }
    root.close();
}

void drawFiles() {
#if CONFIG_IDF_TARGET_ESP32S3
 if(sdCardOK&&rootOpenOK&&fileCount>0&&!fileDetail){drawList(true);return;}
#endif
    if (pageFresh) {
        title("FILES / SD");
        footer("S/X move  ENTER info  R retry  ESC back");
    }
    if (!sdCardOK || !rootOpenOK) {
        text(12, 78, sdCardOK ? "Cannot read SD root." : "No SD card mounted.", bright);
        text(12, 100, "The shell also works without a card.", muted);
        text(12, 122, "Insert a card, then press R to retry.", muted);
    } else if (fileCount == 0) {
        text(12, 78, "No files in the SD root.", bright);
    } else if (fileDetail) {
        String name = fileNames[selectedFile];
        for (int row = 0; row < 3 && row * 48 < int(name.length()); ++row) {
            text(12, 76 + row * 12, name.substring(row * 48, (row + 1) * 48).c_str(), bright);
        }
        char line[48];
        snprintf(line, sizeof(line), "Size: %lu bytes", (unsigned long)fileSizes[selectedFile]);
        text(12, 124, line, muted);
        text(12, 149, "Read-only file information.", muted);
        text(12, 168, "Viewers will be added as SD apps.", muted);
    } else {
        if (pageFresh) text(12, 64, filesLimited ? "ROOT / first 32 files" : "ROOT / read-only", muted);
        drawList(true);
    }
}

int preferenceCount(){
#if CONFIG_IDF_TARGET_ESP32S3
 return PreferenceGroups::count(settingsGroup,BPC_ENABLE_DIAGNOSTICS);
#else
 return 3;
#endif
}
void drawSettings(){
#if CONFIG_IDF_TARGET_ESP32S3
                                                        
#else
 title("PREFERENCE");
#endif
 char values[24][24]={};strlcpy(values[0],themes[theme].name,sizeof(values[0]));snprintf(values[1],sizeof(values[1]),"%u",menuTextSize);strlcpy(values[2],bootAnimation?"ON":"OFF",sizeof(values[2]));
 const char* names[]={"Color theme","Menu text size","Boot animation","Battery","Vibration","Encoder direction","Idle LED","Energy saving","Wi-Fi connection","TFT power control","Hardware Test","Vibration strength","LED brightness","Keyboard","Button vibration","Sound effects","Effects volume","Status","System info","Media volume","Turn main display OFF","5V peripherals","Discharge / time left","Encoder calibration"};
#if CONFIG_IDF_TARGET_ESP32S3
 const auto& c=SystemSettings::get();snprintf(values[12],24,"%u / 5 (%u%%)",c.ledLevel,SystemSettings::ledPercent(c.ledLevel));snprintf(values[11],24,"%u / 5",c.hapticLevel);strlcpy(values[3],"Open",24);strlcpy(values[4],c.haptics?(c.energySaving?"ON / suspended":"ON"):"OFF",24);strlcpy(values[5],c.encoderReversed?"REVERSED":"NORMAL",24);
 const char* ledShort[]={"Cyan","Warm gold","Red","Violet","Rainbow"};strlcpy(values[6],ledShort[c.idleLED],24);strlcpy(values[7],c.energySaving?"ON":"OFF",24);strlcpy(values[8],NetworkService::state().connected?"CONNECTED":"Open",24);strlcpy(values[9],S3Board::screenOffByButton()?"OFF / U21 removed":"ON / U21 removed",24);strlcpy(values[10],"Open",24);
#endif
#if CONFIG_IDF_TARGET_ESP32S3
 strlcpy(values[13],"Open",24);
 strlcpy(values[14],c.buttonHaptics?(c.energySaving||!c.haptics?"ON / suspended":"ON"):"OFF",24);
 const auto fx=ShellSounds::config();strlcpy(values[15],fx.enabled?"ON":"OFF",24);
 snprintf(values[16],24,"%u%%",fx.volume);strlcpy(values[17],"Open",24);strlcpy(values[18],"Open",24);
 snprintf(values[19],24,"%u%%",SharedAudio::volume());
 strlcpy(values[20],"FPC4 / SPACE x3 wakes",24);strlcpy(values[21],SystemSettings::peripheral5VEnabled()?"ON":"OFF / USB may supply",24);strlcpy(values[22],"Open",24);
 snprintf(values[23],24,"%u edges / step",S3Board::encoderMode());
 const int current=PreferenceGroups::item(settingsGroup,settingsIndex);
 WheelMenu::draw(settingsWheel,preferenceCount(),[&](int index){return settingsGroup<0?PreferenceGroups::name(index):names[PreferenceGroups::item(settingsGroup,index)];},bright,menuTextSize,0,24,320,216,settingsGroup<0?"PREFERENCE":PreferenceGroups::name(settingsGroup),settingsGroup<0?"":values[current],preferenceNotice);
#else
 if(canvasReady)beginCanvas();int first=settingsIndex>=6?settingsIndex-5:0;
 for(int row=0;row<6&&first+row<preferenceCount();++row){int index=first+row,y=row*23;bool active=index==settingsIndex;
#if CONFIG_IDF_TARGET_ESP32S3
  int i=PreferenceGroups::item(settingsGroup,index);const char* label=settingsGroup<0?PreferenceGroups::name(index):names[i];const char* value=settingsGroup<0?"Open":values[i];
#else
  int i=index;const char* label=names[i];const char* value=values[i];
#endif
  if(canvasReady){canvas.fillRect(7,y,304,21,active?1:0);canvasText(12,y+6,label,active?0:1,1,active?1:0);canvasText(192,y+6,value,active?0:1,1,active?1:0);}
  else{tft.fillRect(8,72+y,304,21,active?bright:TFT_BLACK);text(13,78+y,label,active?TFT_BLACK:bright,1,active?bright:TFT_BLACK);text(193,78+y,value,active?TFT_BLACK:bright,1,active?bright:TFT_BLACK);}
 }
 if(canvasReady)presentCanvas(72,138);text(12,214,preferenceNotice[0]?preferenceNotice:"ENTER change/open / ESC menu",muted);
 if(pageFresh)footer("S/X select ENTER change ESC back");
#endif
}

void drawInfo() {
    title("SYSTEM INFO");
    char lines[12][49];
    snprintf(lines[0], sizeof(lines[0]), "Shell %s / %s", VERSION, ESP.getChipModel());
    snprintf(lines[1], sizeof(lines[1]), "CPU %u MHz / %u cores", ESP.getCpuFreqMHz(), ESP.getChipCores());
    snprintf(lines[2], sizeof(lines[2]), "Flash: %lu bytes", (unsigned long)ESP.getFlashChipSize());
    snprintf(lines[3], sizeof(lines[3]), "Heap: %lu free / %lu total", (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getHeapSize());
    snprintf(lines[4], sizeof(lines[4]), "Largest block: %lu bytes", (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    snprintf(lines[5], sizeof(lines[5]), "PSRAM: %s / %lu bytes", psramFound() ? "found" : "not enabled", (unsigned long)ESP.getPsramSize());
    snprintf(lines[6], sizeof(lines[6]), "TFT: ST7789 / 320x240 / SPI %u MHz", SPI_FREQUENCY / 1000000);
    snprintf(lines[7], sizeof(lines[7]), "Keyboard: %s / addr 0x%02X", Keypad.ready() ? "TCA8418" : "not found", Keypad.address());
    snprintf(lines[8], sizeof(lines[8]), "OLED: %s / addr 0x%02X", oledOK ? "SSD1306 128x32" : "not found", oledAddress);
    snprintf(lines[9], sizeof(lines[9]), "SD: %s", sdCardOK ? "mounted / HSPI 4 MHz" : "not mounted");
#if CONFIG_IDF_TARGET_ESP32S3
    uint16_t mv; uint8_t soc;
    if (S3Board::battery(mv, soc)) snprintf(lines[10], sizeof(lines[10]), "Battery: %u mV / ~%u%%", mv, soc);
    else snprintf(lines[10], sizeof(lines[10]), "%s", S3Board::batteryStateText());
    const size_t batteryLineLength = strlen(lines[10]);
    memset(lines[10]+batteryLineLength, ' ', sizeof(lines[10])-1-batteryLineLength);
    lines[10][sizeof(lines[10])-1] = 0;
#else
    snprintf(lines[10], sizeof(lines[10]), "WiFi: off / Bluetooth: off");
#endif
    snprintf(lines[11], sizeof(lines[11]), ClockService::nowMillis() ? "Clock: real time / RTC since last power-on" : "Clock: open Wi-Fi transfer to synchronize");
    for (int i = 0; i < 12; ++i) text(12, 66 + i * 12, lines[i], i == 0 ? bright : muted);
    footer("R refresh  ESC back");
}

#if CONFIG_IDF_TARGET_ESP32S3
void drawPower(){BatteryApp::invalidate();BatteryApp::draw();if(pageFresh)footer("ENCODER / TAB: page   ENTER: Save battery");}

#endif

#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
void drawDiagnostics() {
    if(pageFresh)title("HARDWARE DIAGNOSTICS");
    const unsigned pages=max(1u,(BoardDiagnostics::lineCount()+10)/11);
    diagnosticPage=min(diagnosticPage,pages-1);
    if(canvasReady){
        beginCanvas();
        for(unsigned i=0;i<11;++i)canvasText(11,2+i*12,BoardDiagnostics::line(diagnosticPage*11+i),i==0?1:2);
        presentCanvas(64,144);
    } else {
        tft.fillRect(1,64,318,144,TFT_BLACK);
        for(unsigned i=0;i<11;++i)text(12,66+i*12,BoardDiagnostics::line(diagnosticPage*11+i),muted);
    }
    char hint[50];snprintf(hint,sizeof(hint),"S/X page %u/%u  ENTER report  ESC back",diagnosticPage+1,pages);
    footer(hint);
}
#endif

void drawKeyboard() {
#if CONFIG_IDF_TARGET_ESP32S3
    KeyboardTest::invalidate();
#else

    title("KEYBOARD TEST");
    tft.fillRect(8, 63, 304, 37, TFT_BLACK);
    char line[48];
    snprintf(line, sizeof(line), "Last: %-18s R%u C%u", lastKeyName, Keypad.lastRow(), Keypad.lastCol());
    text(12, 66, line, bright);
    snprintf(line, sizeof(line), "SHIFT:%u CTRL:%u ALT:%u FN:%u CAPS:%u",
             Keypad.isShiftPressed(), Keypad.isCtrlPressed(), Keypad.isAltPressed(),
             Keypad.isFnPressed(), Keypad.isCapsLockOn());
    text(12, 83, line, muted);
#if CONFIG_IDF_TARGET_ESP32S3
    const char* labels[4][6] = {
        {"Q/ESC","W","E","R","T","Y/BK"},
        {"A/TAB","S/UP","D","F","G","H"},
        {"Z/LFT","X/DN","C/RGT","V","B","ENTER"},
        {"CTRL","FN","--","SPACE","SHIFT","N"}
    };
#else
    const char* labels[5][10] = {
        {"ESC","Q","W","E","R","T","Y","U","I","O"},
        {"TAB","A","S","D","F","G","H","J","K","L"},
        {"SHF","Z","X","C","V","B","N","M","<>",":;"},
        {"CTL","ALT","FN","CAP","-","SPC","-","!*%","()","\""},
        {"WIF","MNU","P","[]","?/","-","BK","ENT","$","#@"}
    };
#endif
    for (uint8_t row = 0; row < KEYPAD_ROWS; ++row) {
        for (uint8_t col = 0; col < KEYPAD_COLS; ++col) {
            const KeyCode key = Keypad.keyAt(row, col);
#if CONFIG_IDF_TARGET_ESP32S3
            const bool active = Keypad.isSwitchPressed(col*4+row);
#else
            const bool active = Keypad.isPressed(key) ||
                (key == KEY_FN && Keypad.isFnPressed()) ||
                (key == KEY_CAPS_LOCK && Keypad.isCapsLockOn());
#endif
            const int step = 300 / KEYPAD_COLS;
            const int x = 10 + col * step, y = 107 + row * 17;
            tft.fillRect(x, y, step - 2, 15, active ? bright : TFT_BLACK);
            tft.drawRect(x, y, step - 2, 15, muted);
            text(x + 4, y + 4, labels[row][col], active ? TFT_BLACK : muted, 1,
                 active ? bright : TFT_BLACK);
        }
    }
    text(12, 203, Keypad.ready() ? "Press keys; held keys are highlighted." : "Keyboard not detected. Check I2C.", muted);
    footer("ESC back  FN/CAPS are toggle keys");

#endif
}

#if CONFIG_IDF_TARGET_ESP32S3
void drawEncoderCalibration(){
    if(pageFresh){
        tft.fillRect(0,24,320,216,TFT_BLACK);
        title("ENCODER CALIBRATION");
        if(calStage==0){
            text(10,68,"Use the keyboard, not the wheel.",bright);
            text(10,86,"Turn exactly 10 physical clicks right,",muted);
            text(10,102,"then 10 left, when prompted.",muted);
            text(10,125,"No vibration or encoder sounds.",bright);
            text(10,145,"Nothing saved until the final ENTER.",muted);
        }else if(calStage==1||calStage==2){
            text(10,67,calStage==1?"1 / 2   10 clicks CLOCKWISE":"2 / 2   10 clicks COUNTERCLOCKWISE",bright);
            text(10,84,"Stop at a click. Press ENTER when done.",muted);
        }else{
            text(10,65,calAuto?"Calibration result":"Signal not consistent - manual test",bright);
            text(10,82,"S/X: edges   Z/C: direction",muted);
            text(10,193,"Turn wheel: check preview count.",muted);
        }
        footer(calStage==0?"ENTER start   ESC cancel":calStage==3?"ENTER save   ESC cancel":"ENTER next   ESC cancel");
    }
    if(calStage==0)return;
    const auto stats=S3Board::encoderStatus();const auto reading=calDelta(stats);
    char line[60];
    tft.fillRect(8,98,304,90,TFT_BLACK);
    if(calStage==3){
        snprintf(line,sizeof(line),"%u edges/step   %s",calMode,calReverse?"REVERSED":"NORMAL");
        text(10,101,line,bright);
        int32_t steps=int32_t((stats.stepsPlus-calBase.stepsPlus)-(stats.stepsMinus-calBase.stepsMinus));if(calReverse)steps=-steps;
        snprintf(line,sizeof(line),"Preview: %+ld steps",(long)steps);text(10,118,line,bright,2);
        snprintf(line,sizeof(line),"CW %+ld / CCW %+ld raw edges",(long)EncoderCalibration::net(calCW),(long)EncoderCalibration::net(calCCW));text(10,143,line,muted);
    }else{
        snprintf(line,sizeof(line),"Raw net edges: %+ld",(long)EncoderCalibration::net(reading));text(10,101,line,bright,2);
        snprintf(line,sizeof(line),"A edges: %lu   B edges: %lu",(unsigned long)reading.a,(unsigned long)reading.b);text(10,126,line,bright);
        snprintf(line,sizeof(line),"A=%u  B=%u   invalid=%lu",stats.ab&1,(stats.ab>>1)&1,(unsigned long)reading.invalid);text(10,143,line,muted);
    }
    snprintf(line,sizeof(line),"Invalid: %lu   gap max: %lu us",(unsigned long)reading.invalid,(unsigned long)stats.maxGap);text(10,159,line,muted);
    text(10,175,stats.background?"Background sampling: 4 kHz target":"WARNING: sampler fallback",stats.background?muted:bright);
    if(calStage==3){tft.fillRect(8,207,304,12,TFT_BLACK);text(10,208,calNotice,bright);}
}
void calibrationKey(KeyCode key){
    if(key==KEY_ESC||key==KEY_MENU){go(Screen::Settings);return;}
    if(!S3Board::ready()){strlcpy(calNotice,"MCP unavailable",sizeof(calNotice));return;}
    if(calStage==0&&key==KEY_ENTER){
        calBase=S3Board::encoderStatus();calStage=1;pageFresh=dirty=true;return;
    }
    if(calStage==1&&key==KEY_ENTER){
        const auto now=S3Board::encoderStatus();calCW=calDelta(now);calBase=now;calStage=2;pageFresh=dirty=true;return;
    }
    if(calStage==2&&key==KEY_ENTER){
        const auto now=S3Board::encoderStatus();calCCW=calDelta(now);
        const auto result=EncoderCalibration::infer(calCW,calCCW);
        calAuto=calChoice=result.edges!=0;
        if(calAuto){calMode=result.edges;calReverse=result.reversed;strlcpy(calNotice,"Check one click = one step.",sizeof(calNotice));}
        else strlcpy(calNotice,"Check contacts or choose S/X to test.",sizeof(calNotice));
        S3Board::encoderTrialMode(calMode);calBase=S3Board::encoderStatus();calStage=3;pageFresh=dirty=true;
        Serial.printf("[ENC CAL] CW=%ld A=%lu B=%lu invalid=%lu / CCW=%ld A=%lu B=%lu invalid=%lu / mode=%u auto=%u\r\n",
          (long)EncoderCalibration::net(calCW),(unsigned long)calCW.a,(unsigned long)calCW.b,(unsigned long)calCW.invalid,
          (long)EncoderCalibration::net(calCCW),(unsigned long)calCCW.a,(unsigned long)calCCW.b,(unsigned long)calCCW.invalid,calMode,calAuto);
        return;
    }
    if(calStage!=3)return;
    if(key==KEY_S||key==KEY_X){
        calMode=key==KEY_X?(calMode==4?1:calMode*2):(calMode==1?4:calMode/2);
        calChoice=true;calAuto=false;S3Board::encoderTrialMode(calMode);calBase=S3Board::encoderStatus();
        strlcpy(calNotice,"Manual test - save only if stable.",sizeof(calNotice));dirty=true;return;
    }
    if(key==KEY_Z||key==KEY_C){calReverse=!calReverse;calBase=S3Board::encoderStatus();dirty=true;return;}
    if(key==KEY_ENTER){
        if(!calChoice){strlcpy(calNotice,"Select a manual mode or cancel.",sizeof(calNotice));dirty=true;return;}
        const bool oldReverse=SystemSettings::encoderReversed();
        bool ok=SystemSettings::setEncoderReversed(calReverse);
        if(ok&&!S3Board::saveEncoderMode(calMode)){SystemSettings::setEncoderReversed(oldReverse);ok=false;}
        if(!ok){strlcpy(calNotice,"Save failed. Previous settings kept.",sizeof(calNotice));dirty=true;return;}
        go(Screen::Settings);strlcpy(preferenceNotice,"Encoder calibration saved",sizeof(preferenceNotice));return;
    }
}
#endif
void paint() {
    switch (screen) {
    case Screen::Network:
#if CONFIG_IDF_TARGET_ESP32S3
        NetworkApp::invalidate();NetworkApp::draw();
#endif
        break;
    case Screen::DeepSleep: break;
    case Screen::EncoderCalibration:
#if CONFIG_IDF_TARGET_ESP32S3
        drawEncoderCalibration();
#endif
        break;
    case Screen::KeyboardMenu:
#if CONFIG_IDF_TARGET_ESP32S3
        WheelMenu::draw(keyboardWheel,4,[](int i){return i==0?(Keypad.gpioRecovery()?"Scanner: GPIO":"Scanner: FIFO"):i==1?(Keypad.automaticDetection()?"[X] Auto detection":"[ ] Auto detection"):i==2?"Keyboard test":"Instruction";},bright,menuTextSize,0,24,320,216,"KEYBOARD",keyboardWheel.cursor==1?"Automatic FIFO/GPIO detection":Keypad.backendStatus(),keyboardNotice);
#endif
        break;
    case Screen::KeyboardConfirm:
#if CONFIG_IDF_TARGET_ESP32S3
        {
        if(pageFresh){
        char heading[40];snprintf(heading,sizeof(heading),"SWITCH TO %s?",KeyboardBackend::name(pendingKeyboardMode));
        tft.fillRect(0,24,320,108,TFT_BLACK);text(6,29,heading,bright,2);
        text(6,50,"Keyboard input may stop working.",muted);
        text(6,64,"If a mode fails, recover using PuTTY:",muted);
        text(6,78,"keypad gpio / keypad fifo / keypad auto",bright);
        text(6,92,"Selection is saved and survives restart.",muted);
        text(6,106,"Auto: FIFO trial, then GPIO if unverified.",muted);
        }
        WheelMenu::draw(keyboardConfirmWheel,2,[](int i){return i?"Yes, switch":"No, keep mode";},bright,menuTextSize,0,132,320,108);
        }
#endif
        break;
    case Screen::KeyboardGuide:
#if CONFIG_IDF_TARGET_ESP32S3
        KeyboardGuide::invalidate();
#endif
        break;
    case Screen::Home: drawHome(); break;
    case Screen::Terminal: drawTerminal(); break;
    case Screen::App: drawApp(); break;
    case Screen::Files: drawFiles(); break;
    case Screen::Settings: drawSettings(); break;
    case Screen::Info: drawInfo(); break;
    case Screen::Keyboard: drawKeyboard(); break;
    case Screen::Commands: drawCommandMenu(); break;
    case Screen::Transfer: break;                                                
    case Screen::Diagnostics:
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
        drawDiagnostics();
#endif
        break;
    case Screen::HardwareTest:
#if CONFIG_IDF_TARGET_ESP32S3
        HardwareTest::invalidate();
#endif
        break;
    case Screen::Power:
#if CONFIG_IDF_TARGET_ESP32S3
        drawPower();
#endif
        break;
    case Screen::SDApp:
        title(currentAppLabel);
        for (int row=0; row<3 && row*48<int(strlen(imageLaunchError)); ++row) {
            char line[49]; strlcpy(line,imageLaunchError+row*48,sizeof(line));
            text(12,96+row*14,line,bright);
        }
        footer("ENTER retry  ESC back  MENU terminal");
        break;
    }
    dirty = false;
    pageFresh = false;
}

void drawOled() {
#if CONFIG_IDF_TARGET_ESP32S3
    if(HardwareTest::active()||SleepService::active()){oledDirty=false;return;}
#endif
    if (!oledOK) return;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.print("STERN OS ");
    display.println(screenNames[uint8_t(screen)]);
#if CONFIG_IDF_TARGET_ESP32S3
    const auto& p = S3Board::power();
    batteryIcon(display, 0, 9, 18, 9, SSD1306_WHITE);
    display.setCursor(24, 9);
    if (p.state == S3Board::BatteryState::Valid) {
        display.print(p.percent); display.print("% ");
        display.print(powerTag());
        display.setCursor(0, 24);
        char v[24]; snprintf(v, sizeof(v), "%u.%02uV %s", p.millivolts/1000, (p.millivolts%1000)/10,
                             p.chargerValid ? p.full ? "FULL" : p.charging ? "CHARGING" : "NO CHARGE" : "");
        display.print(v);
    } else {
        display.print("BAT --");
        display.setCursor(0, 24);
        switch (p.state) {
        case S3Board::BatteryState::Checking: display.print("CHECKING BATTERY"); break;
        case S3Board::BatteryState::GaugeUnavailable: display.print("NO BAT / GAUGE OFF"); break;
        case S3Board::BatteryState::ReadError: display.print("BAT SENSOR ERROR"); break;
        default: display.print("NO VALID BAT VOLTAGE"); break;
        }
    }
#else
    display.print("SD:"); display.print(sdCardOK ? "OK" : "--");
    display.print(" K:"); display.print(Keypad.ready() ? "OK" : "--");
    display.print(" "); display.print((unsigned long)(ESP.getFreeHeap() / 1024)); display.println("K");
    display.print("KEY:"); display.println(lastKeyName);
    if (Keypad.isShiftPressed()) display.print("SH ");
    if (Keypad.isCtrlPressed()) display.print("CT ");
    if (Keypad.isAltPressed()) display.print("AL ");
    if (Keypad.isFnPressed()) display.print("FN ");
    if (Keypad.isCapsLockOn()) display.print("CAPS ");
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    display.setTextColor(SSD1306_WHITE);display.setCursor(104,9);
    display.print(Keypad.inputMode()==BPCInput::Mode::Numbers?"123":Keypad.inputMode()==BPCInput::Mode::Letters?"LET":"DEF");
#endif
    display.display();
    oledDirty = false;
    lastOledDraw = millis();
}

void openFiles() { scanFiles(); go(Screen::Files); }

void openCommandMenu() {
    if (screen == Screen::Settings) saveSettings();
    go(Screen::Commands);
}

void appInstallProgress(const char* phase, uint8_t percent) {
#if CONFIG_IDF_TARGET_ESP32S3
    if (percent == 100 && !strcmp(phase, "Starting application")) {
        const auto effects=ShellSounds::config();
        if (effects.enabled && effects.volume && !SystemSettings::energySaving()) {
            ShellSounds::play(ShellSounds::Effect::Enter);
            const uint32_t started=millis();
            do {
                S3Board::poll();
                ShellSounds::poll();
                delay(2);
            } while (uint32_t(millis()-started)<110);
            ShellSounds::stop();
        }
    }
    if(MusicLaunch::active()){MusicLaunch::progress(phase,percent);return;}
    if(VideoLaunch::active()){VideoLaunch::progress(phase,percent);return;}
#endif
    static char previousPhase[32] = {};
    static int previousStep = -1;
    const int step = percent / 5;
    if (strcmp(previousPhase, phase) == 0 && previousStep == step) return;
    strlcpy(previousPhase, phase, sizeof(previousPhase)); previousStep = step;
    Serial.printf("SD app: %s / %u%%\n", phase, percent);
    tft.fillRect(8, 141, 304, 62, TFT_BLACK);
    text(12, 145, phase, bright);
    tft.drawRect(12, 166, 296, 12, muted);
    tft.fillRect(14, 168, 292 * percent / 100, 8, bright);
    text(12, 190, "Keep power connected during installation.", muted);
}

void launchImageViewer() {
#if CONFIG_IDF_TARGET_ESP32S3
    if(BoardDiagnostics::activeTest()){Serial.println("Stop the active test with diag stop before launching an app.");return;}
#endif
    selected = 5; imageLaunchError[0] = 0; saveSettings();
    go(Screen::App); paint();
    if (!sdCardOK) { mountSD(); header(); }
    if (!sdCardOK) strlcpy(imageLaunchError, "No SD card. Insert card and press ENTER.", sizeof(imageLaunchError));
    else AppLoader::launchImages(imageLaunchError, sizeof(imageLaunchError), appInstallProgress);
                                                                           
    refreshPage(); paint();
}

void launchSDApp(const char* id) {
#if CONFIG_IDF_TARGET_ESP32S3
    if(BoardDiagnostics::activeTest()){Serial.println("Stop the active test with diag stop before launching an app.");return;}
#endif
    const SDApps::App* a=SDApps::find(id);
    if (!a) { logLine("App not found. Upload it in Wi-Fi transfer."); return; }
    strlcpy(currentAppId,a->id,sizeof(currentAppId));
    strlcpy(currentAppRole,a->role,sizeof(currentAppRole));
    strlcpy(currentAppLabel,a->label,sizeof(currentAppLabel));
    imageLaunchError[0]=0; saveSettings();go(Screen::SDApp);
#if CONFIG_IDF_TARGET_ESP32S3
    const bool music=!strcmp(currentAppId,"mp3_player");
    const bool video=!strcmp(currentAppId,"video_player");
    if(music)MusicLaunch::begin();else if(video)VideoLaunch::begin();else paint();
#else
    paint();
#endif
    AppLoader::launch(currentAppId,currentAppRole,imageLaunchError,sizeof(imageLaunchError),appInstallProgress);
#if CONFIG_IDF_TARGET_ESP32S3
    if(music)MusicLaunch::end();else if(video)VideoLaunch::end();
#endif
    refreshPage();paint();
}

void openTransfer() {
#if CONFIG_IDF_TARGET_ESP32S3
    if(BoardDiagnostics::activeTest()){Serial.println("Stop the active test with diag stop before starting transfer.");return;}
#endif
    if(!sdCardOK)mountSD();
    go(Screen::Transfer);
    canvas.deleteSprite(); canvasReady=false;
    if(!Transfer::begin(bright)) {
        go(Screen::Terminal);logLine("Wi-Fi could not start. Retry or check free RAM.");
    }
}

void keypadConsoleStatus(){
#if CONFIG_IDF_TARGET_ESP32S3
    if(MatrixProbe::active())Serial.println("GPIO matrix test active: normal scanner is intentionally suspended.");
    Serial.println(Keypad.gpioRecovery()?"Backend: GPIO recovery (native FIFO bypassed)":"Backend: native keypad scanner/FIFO");
    Serial.printf("Saved selection: %s; automatic detection=%s; %s\r\n",KeyboardBackend::name(Keypad.backendMode()),Keypad.automaticDetection()?"ON":"OFF",Keypad.backendStatus());
    const uint8_t address=Keypad.address()?Keypad.address():0x34;
    Serial.printf("KEYPAD cached-ready=%u addr=0x%02X SDA=%u SCL=%u INT=%u; mode=%s\r\n",Keypad.ready(),address,digitalRead(8),digitalRead(9),digitalRead(15),Keypad.inputModeName());
    const uint8_t registers[]={1,2,3,0x1d,0x1e,0x1f,0x23,0x24,0x25,0x29,0x2a,0x2b};
    for(uint8_t reg:registers){
        Wire.beginTransmission(address);Wire.write(reg);
        if(Wire.endTransmission(false)||Wire.requestFrom(address,uint8_t(1))!=1)Serial.printf("  reg=0x%02X: I2C READ FAILED\r\n",reg);
        else Serial.printf("  reg=0x%02X: 0x%02X\r\n",reg,unsigned(uint8_t(Wire.read())));
    }
    if(Keypad.gpioRecovery())Serial.println("GPIO: CFG=00 mux=00/00/00 DIR=00/3F/00 debounce=FF/FF/03; key events are generated by host scanning.");
    else Serial.println("Expected native CFG=01 ROW=0F COL=3F/00 DIR=00/00/00. Correct registers do not prove physical key contacts. FIFO events are not consumed.");
#endif
}

bool systemCommand(const char* raw){
    const auto action=ShellConsole::parse(raw);
    if(action==ShellConsole::Action::None)return false;
    if(action==ShellConsole::Action::KeypadStatus){keypadConsoleStatus();return true;}
    if(action==ShellConsole::Action::KeypadStop){MatrixProbe::stop();return true;}
    if(action==ShellConsole::Action::KeypadTest&&Transfer::active()){Serial.println("Close Wi-Fi Transfer before starting the GPIO matrix test.");return true;}
#if CONFIG_IDF_TARGET_ESP32S3
    if(SleepService::active())SleepService::cancel();
                                                                              
    if(HardwareTest::active())HardwareTest::close();
    if(BoardDiagnostics::activeTest()||BoardDiagnostics::inputCapture())BoardDiagnostics::command("diag stop");
#endif
    if(action==ShellConsole::Action::KeypadTest){MatrixProbe::start();return true;}
    MatrixProbe::stop(false);
    if(action==ShellConsole::Action::KeypadGPIO||action==ShellConsole::Action::KeypadFIFO||action==ShellConsole::Action::KeypadAuto){
        const auto mode=action==ShellConsole::Action::KeypadAuto?KeyboardBackend::Mode::Automatic:action==ShellConsole::Action::KeypadGPIO?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO;
        Serial.println(KeyboardBackend::warning());
        const bool ok=Keypad.setBackend(mode);
        Serial.println(ok?"Keyboard selection saved and started. Test ENTER / S / X / FN.":"Keyboard save/start FAILED; run keypad status. Recovery: keypad gpio.");
        if(displaysReady()&&!Transfer::active())go(Screen::Commands);
        return true;
    }
    if(action==ShellConsole::Action::KeypadReset){
        Serial.println("Restarting keyboard scanner; existing input mapping preserved.");
        keypadConsoleStatus();
        const bool ok=Keypad.begin();
        Serial.println(ok?"KEYPAD setup verified. Press ENTER / S / X / FN to check real events.":"KEYPAD setup FAILED. Check I2C / power / wiring.");
        keypadConsoleStatus();
        if(displaysReady()&&!Transfer::active())go(Screen::Commands);
        return true;
    }
    if(screen==Screen::Settings)saveSettings();
    if(Transfer::active())Transfer::stop();
#if CONFIG_IDF_TARGET_ESP32S3
    S3Board::cancelMenuHaptic();StatusLED::sleepOff();
    Keypad.prepareHandoff();
#endif
    Serial.println("Rebooting STERN OS...");Serial.flush();
    ESP.restart();return true;
}

void processCommand(const char* raw) {
    if(systemCommand(raw))return;
    if(MatrixProbe::active()){Serial.println("GPIO matrix test active; use keypad stop before other shell actions.");return;}
    String cmd(raw);
    cmd.trim();
    cmd.toLowerCase();
    if (screen == Screen::Settings) saveSettings();
    if (cmd == "chat" || cmd == "messenger") {
#if CONFIG_IDF_TARGET_ESP32S3
        if (BoardDiagnostics::activeTest() || BoardDiagnostics::inputCapture()) {
            Serial.println("Stop diagnostics with diag stop before opening Messenger.");
            return;
        }
        ShellSounds::stop();
#endif

        if (screen != Screen::Messenger) {
            go(Screen::Messenger);
            canvas.deleteSprite();
            canvasReady=false;
            Messenger::begin(bright,muted);
        }
        return;
    }

#if CONFIG_IDF_TARGET_ESP32S3
    if(cmd=="haptics"){bool ok=SystemSettings::setHapticsEnabled(!SystemSettings::hapticsPreferred());logLine(ok?(SystemSettings::hapticsPreferred()?(SystemSettings::energySaving()?"System vibration ON / suspended":"System vibration ON"):"System vibration OFF"):"Cannot save system vibration setting");go(Screen::Commands);return;}
    if(cmd=="sleep"){saveSettings();go(Screen::DeepSleep);SleepService::begin(bright,muted);return;}
#if BPC_ENABLE_DIAGNOSTICS
    if(cmd=="hwtest") {
        if(BoardDiagnostics::activeTest()||BoardDiagnostics::inputCapture()){
            logLine("Stop active diagnostics with diag stop first.");return;
        }
        go(Screen::HardwareTest);HardwareTest::begin(bright,muted,menuTextSize);return;
    }
    if(cmd=="diag") { BoardDiagnostics::report();go(Screen::Diagnostics);return; }
#endif
    if(cmd.startsWith("diag "))ShellSounds::stop();
    if(BoardDiagnostics::command(cmd.c_str()))return;
#endif
    go(Screen::Terminal);
    if (cmd.length() == 0) return;
    char echoed[LINE_CHARS + 1];
    snprintf(echoed, sizeof(echoed), "> %s", cmd.c_str());
    logLine(echoed);
    if (cmd == "help") {
        logLine("menu  - application menu");
        logLine("ls    - files on SD (read-only)");
        logLine("gui   - appearance settings");
        logLine("info  - hardware and free memory");
        logLine("keys  - keyboard test");
        logLine("status / clear / help");
        logLine("reboot / rst - restart ESP32");
        logLine("keypad status / keypad reset");
        logLine("keypad test / keypad stop - matrix test");
        logLine("keypad gpio / keypad fifo / keypad auto");
        logLine("Terminal from menu; TAB/ESC - leave");
        logLine("img   - launch SD image viewer");
        logLine("wifi  - photos, SD apps and clock");
#if CONFIG_IDF_TARGET_ESP32S3
        logLine("power - battery level and charging status");
#if BPC_ENABLE_DIAGNOSTICS
        logLine("diag  - hardware diagnostics / PuTTY tests");
#endif
#endif
        logLine("nes, txt, dino, donut, gameoflive: next stage");
    } else if (cmd == "menu" || cmd == "commands") openCommandMenu();
    else if (cmd == "wifi" || cmd == "transfer") openTransfer();
    else if (cmd.startsWith("sd:")) launchSDApp(cmd.substring(3).c_str());
    else if (cmd == "img" || cmd == "images") launchImageViewer();
    else if (cmd == "info") go(Screen::Info);
#if CONFIG_IDF_TARGET_ESP32S3
    else if (cmd == "power" || cmd == "battery") go(Screen::Power);
#endif
    else if (cmd == "keys") go(Screen::Keyboard);
    else if (cmd == "gui") go(Screen::Settings);
    else if (cmd == "ls") openFiles();
    else if (cmd == "terminal") {}
    else if (cmd == "clear") { historyCount = 0; ++historyRevision; }
    else if (cmd == "status") {
        logLine(sdCardOK ? "SD: mounted" : "SD: not mounted");
        logLine(Keypad.ready() ? "Keyboard: ready" : "Keyboard: not found");
        logLine(oledOK ? "OLED: ready" : "OLED: not found");
        logLine("WiFi/Bluetooth: off");
        logValue("Free heap bytes: ", ESP.getFreeHeap());
    } else if (cmd == "nes" || cmd == "txt" || cmd == "gameoflive" ||
               cmd == "dino" || cmd == "donut" || cmd == "donat") {
        selected = cmd == "nes" ? 0 : cmd == "txt" ? 1 : cmd == "gameoflive" ? 2 : cmd == "dino" ? 3 : 4;
        const char* ids[]={"nes","editor","life","dino","donut"};
        if(SDApps::find(ids[selected])) launchSDApp(ids[selected]); else go(Screen::App);
    } else if (cmd == "osc" || cmd == "mouth") {
        if(SDApps::find(cmd.c_str()))launchSDApp(cmd.c_str());
        else logLine("Upload this SD application in Wi-Fi transfer.");
    } else logLine("Unknown command. Type help.");
    dirty = true;
}

void navigate(KeyCode key) {
#if CONFIG_IDF_TARGET_ESP32S3
const int direction=key==KEY_S?-1:1;
 if(screen==Screen::Home)homeWheel.step(direction,MENU_COUNT);
 else if(screen==Screen::Settings)settingsWheel.step(direction,preferenceCount());
 else if(screen==Screen::Files&&!fileDetail&&fileCount>0)filesWheel.step(direction,fileCount);
 dirty=oledDirty=true;
#else

    const int direction = key == KEY_S ? -1 : 1;
    const int oldSelected = selected, oldSettings = settingsIndex, oldFile = selectedFile;
    if (screen == Screen::Home) selected = constrain(selected + direction, 0, MENU_COUNT - 1);
    else if (screen == Screen::Settings) settingsIndex = constrain(settingsIndex + direction, 0, preferenceCount()-1);
    else if (screen == Screen::Files && !fileDetail && fileCount > 0)
        selectedFile = constrain(selectedFile + direction, 0, fileCount - 1);
    if (oldSelected != selected || oldSettings != settingsIndex || oldFile != selectedFile)
        dirty = oledDirty = true;

#endif
}

void onKey(KeyCode key) {
    strlcpy(lastKeyName, Keypad.keyName(key), sizeof(lastKeyName));
    oledDirty = true;
#if CONFIG_IDF_TARGET_ESP32S3
    if (Keypad.lastEncoderStep()) {
        static uint32_t lastTrace = 0;
        const uint32_t now = millis();
                                                                            
        const size_t bytes = sizeof("[ENCODER NAV] \r\n") - 1 + strlen(lastKeyName);
        if (uint32_t(now - lastTrace) >= 250 && Serial.availableForWrite() >= int(bytes)) {
            lastTrace = now;
            Serial.printf("[ENCODER NAV] %s\r\n", lastKeyName);
        }
    } else
#endif
    Serial.printf("KEY %s R%u C%u\r\n", lastKeyName, Keypad.lastRow(), Keypad.lastCol());
#if CONFIG_IDF_TARGET_ESP32S3
    if(screen==Screen::EncoderCalibration){calibrationKey(key);return;}
    if(screen==Screen::KeyboardConfirm){
      if(key==KEY_ESC){go(Screen::KeyboardMenu);return;}
      if(key==KEY_S||key==KEY_X){keyboardConfirmWheel.step(key==KEY_S?-1:1,2);dirty=true;return;}
      if(key==KEY_ENTER){
        if(keyboardConfirmWheel.cursor){
          const bool ok=Keypad.setBackend(pendingKeyboardMode);
          strlcpy(keyboardNotice,ok?"Selection saved / test your keys":"Save/start failed / PuTTY: keypad gpio",sizeof(keyboardNotice));
        }
        go(Screen::KeyboardMenu);return;
      }
      return;
    }
    if(screen==Screen::KeyboardMenu){
      if(key==KEY_ESC){go(Screen::Settings);return;}
      if(key==KEY_ENTER||key==KEY_Z||key==KEY_C){
        if(keyboardWheel.cursor<2){
          pendingKeyboardMode=keyboardWheel.cursor==0?(Keypad.gpioRecovery()?KeyboardBackend::Mode::FIFO:KeyboardBackend::Mode::GPIO):Keypad.automaticDetection()?(Keypad.gpioRecovery()?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO):KeyboardBackend::Mode::Automatic;
          go(Screen::KeyboardConfirm);
        }else if(key==KEY_ENTER)go(keyboardWheel.cursor==2?Screen::Keyboard:Screen::KeyboardGuide);
        return;
      }
      if(key==KEY_S||key==KEY_X){keyboardWheel.step(key==KEY_S?-1:1,4);dirty=true;return;}
      return;
    }
#endif
    if (key == KEY_MENU) {
        if (screen == Screen::Settings) saveSettings();
        go(Screen::Terminal);
        return;
    }
    if (screen == Screen::Transfer && key == KEY_ENTER) { Transfer::toggleQR(); return; }
    if (screen == Screen::SDApp && key == KEY_ENTER) { launchSDApp(currentAppId); return; }
    if (screen == Screen::Commands) {
        #if !CONFIG_IDF_TARGET_ESP32S3
        if (key == KEY_TAB) { go(Screen::Terminal); return; }
#endif
        const CommandMenu::Result result = CommandMenu::handleKey(key, millis());
        if (result == CommandMenu::Result::Cancel) return;                             
        else if (result == CommandMenu::Result::Execute) processCommand(CommandMenu::selection());
        else if (key == KEY_S || key == KEY_X) dirty = true;
        return;
    }
#if CONFIG_IDF_TARGET_ESP32S3
    if(screen==Screen::Power){if(BatteryApp::handle(key))go(Screen::Settings);return;}

#endif
    if (key == KEY_ESC) {
        if(preferenceDetail&&(screen==Screen::Info||screen==Screen::Terminal)){go(Screen::Settings);preferenceDetail=false;return;}
        if (screen == Screen::Settings) saveSettings();
        if(screen==Screen::Power){go(Screen::Settings);return;}
        if(screen==Screen::Settings){
#if CONFIG_IDF_TARGET_ESP32S3
         if(settingsGroup>=0){PreferenceGroups::back(settingsGroup,settingsIndex);preferenceNotice[0]=0;refreshPage();return;}
#endif
         go(Screen::Commands);return;
        }
        if (screen == Screen::Files && fileDetail) { fileDetail = false; refreshPage(); }
        else go(Screen::Home);
        return;
    }
                                                                              
    if (screen == Screen::Keyboard) { dirty = true; return; }
    if (key == KEY_TAB) {
#if CONFIG_IDF_TARGET_ESP32S3
                                                                               
                                                                              
        if(screen==Screen::Terminal)go(Screen::Commands);
#else
        if (screen == Screen::Settings) saveSettings();
        go(screen == Screen::Terminal ? Screen::Home : Screen::Terminal);
#endif
        return;
    }
    if (screen == Screen::Terminal) {
        if (key == KEY_ENTER) {
            char submitted[COMMAND_CHARS + 1];
            strlcpy(submitted, command, sizeof(submitted));
            command[0] = 0; commandLength = 0;
#if CONFIG_IDF_TARGET_ESP32S3
            commandPosition = 0;
#endif
            processCommand(submitted);
#if CONFIG_IDF_TARGET_ESP32S3
        } else if(key==KEY_LEFT) {
            if(commandPosition)--commandPosition;
        } else if(key==KEY_RIGHT) {
            if(commandPosition<commandLength)++commandPosition;
        } else if(key==KEY_BACK) {
            if(commandPosition){memmove(command+commandPosition-1,command+commandPosition,commandLength-commandPosition+1);--commandPosition;--commandLength;}
        } else {
            const char ch=Keypad.getChar();
            if(ch>=32&&ch<=126&&commandLength<COMMAND_CHARS){
                memmove(command+commandPosition+1,command+commandPosition,commandLength-commandPosition+1);
                command[commandPosition++]=ch;++commandLength;
            }
        }
#else
        } else if (key == KEY_BACK) {
            if (commandLength) command[--commandLength] = 0;
        } else {
            const char ch = Keypad.getChar();
            if (ch >= 32 && ch <= 126) {
                if (Keypad.isMultiTap() && commandLength) command[--commandLength] = 0;
                if (commandLength < COMMAND_CHARS) {
                    command[commandLength++] = ch;
                    command[commandLength] = 0;
                }
            }
        }
#endif
        dirty = true;
        return;
    }
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
    if(screen==Screen::Diagnostics){
        const unsigned pages=max(1u,(BoardDiagnostics::lineCount()+10)/11);
        if(key==KEY_S||key==KEY_Z)diagnosticPage=diagnosticPage?diagnosticPage-1:pages-1;
        else if(key==KEY_X||key==KEY_C)diagnosticPage=(diagnosticPage+1)%pages;
        else if(key==KEY_ENTER||key==KEY_R)BoardDiagnostics::report();
        dirty=true;return;
    }
#endif
    if (key == KEY_S || key == KEY_X) {
        navigate(key);
        repeatKey = key;
        lastRepeat = millis();
        return;
    }
    if (screen == Screen::Home && key == KEY_ENTER) {
        if (selected == 5) launchImageViewer();
        else if (selected < SD_APP_COUNT) go(Screen::App);
        else if (selected == 6) openFiles();
        else if (selected == 7) go(Screen::Settings);
        else if (selected == 8) go(Screen::Info);
        else go(Screen::Keyboard);
    } else if (screen == Screen::App && selected == 5 && key == KEY_ENTER) launchImageViewer();
    else if (screen == Screen::Settings && (key == KEY_Z || key == KEY_C || key == KEY_ENTER)) {
        const int delta = key == KEY_Z ? -1 : 1;
#if CONFIG_IDF_TARGET_ESP32S3
        if(settingsGroup<0){if(key==KEY_ENTER){PreferenceGroups::enter(settingsGroup,settingsIndex);preferenceNotice[0]=0;refreshPage();}return;}
        const int setting=PreferenceGroups::item(settingsGroup,settingsIndex);
        const auto& c=SystemSettings::get();bool ok=true;preferenceNotice[0]=0;
        if(setting==0)ok=SystemSettings::setTheme((theme+delta+THEME_COUNT)%THEME_COUNT);
        else if(setting==1)ok=SystemSettings::setMenuSize(menuTextSize==1?2:1);
        else if(setting==2)ok=SystemSettings::setSplash(!bootAnimation);
        else if(setting==13){go(Screen::KeyboardMenu);return;}
        else if(setting==3){go(Screen::Power);return;}
        else if(setting==20){S3Board::setScreenEnabled(false);return;}
        else if(setting==21)ok=SystemSettings::setPeripheral5VEnabled(!SystemSettings::peripheral5VEnabled());
        else if(setting==22){go(Screen::Power);BatteryApp::showRate();return;}
        else if(setting==4)ok=SystemSettings::setHapticsEnabled(!c.haptics);
        else if(setting==14)ok=SystemSettings::setButtonHapticsEnabled(!c.buttonHaptics);
        else if(setting==12)ok=SystemSettings::setLEDLevel(uint8_t((c.ledLevel-1+delta+5)%5+1));
        else if(setting==11){ok=SystemSettings::setHapticLevel(uint8_t((c.hapticLevel-1+delta+5)%5+1));if(ok)S3Board::menuHaptic();}
        else if(setting==5)ok=SystemSettings::setEncoderReversed(!c.encoderReversed);
        else if(setting==23){go(Screen::EncoderCalibration);return;}
        else if(setting==6)ok=SystemSettings::setIdleLED((c.idleLED+delta+SystemSettings::LED_COUNT)%SystemSettings::LED_COUNT);
        else if(setting==7)ok=SystemSettings::setEnergySaving(!c.energySaving);
        else if(setting==8){go(Screen::Network);return;}
        else if(setting==15){auto fx=ShellSounds::config();fx.enabled=!fx.enabled;ok=ShellSounds::configure(fx);}
        else if(setting==16){auto fx=ShellSounds::config();fx.volume=key==KEY_ENTER&&fx.volume==100?0:constrain(int(fx.volume)+delta*5,0,100);ok=ShellSounds::configure(fx);}
        else if(setting==19)ok=SharedAudio::setVolume(constrain(int(SharedAudio::volume())+delta*5,0,100));
        else if(setting==17||setting==18){processCommand(setting==17?"status":"info");preferenceDetail=true;return;}
        else if(setting==9)strlcpy(preferenceNotice,"U21 removed; FPC4 controls TFT3.3V",sizeof(preferenceNotice));
#if BPC_ENABLE_DIAGNOSTICS
        else if(setting==10){processCommand("hwtest");return;}
#endif
        if(!ok)strlcpy(preferenceNotice,"SAVE FAILED / previous value retained",sizeof(preferenceNotice));loadSettings();refreshPage();
#else
        if(settingsIndex==0){theme=(theme+delta+THEME_COUNT)%THEME_COUNT;setPalette();refreshPage();}else if(settingsIndex==1)menuTextSize=menuTextSize==1?2:1;else if(settingsIndex==2)bootAnimation=!bootAnimation;
#endif
        header();
        dirty = true;
    } else if (screen == Screen::Info && key == KEY_R) {
        tft.fillRect(1, BODY_TOP, 318, FOOTER_TOP - BODY_TOP, TFT_BLACK);
        dirty = true;
    } else if (screen == Screen::Files && key == KEY_R) {
        mountSD(); scanFiles(); header(); refreshPage();
    } else if (screen == Screen::Files && key == KEY_ENTER && fileCount > 0) {
        fileDetail = true; refreshPage();
    }
}

#if CONFIG_IDF_TARGET_ESP32S3
bool encoderCommand(const char* command) {
    if(!strcmp(command,"encoder calibrate")){settingsGroup=0;settingsIndex=5;go(Screen::EncoderCalibration);return true;}
    if(!strcmp(command,"encoder status")){
        const auto e=S3Board::encoderStatus();
        Serial.printf("[ENC RAW] A=%u B=%u pos=%lu neg=%lu Aedges=%lu Bedges=%lu invalid=%lu gap=%lu us dropped=%lu mode=%u background=%u\r\n",
          e.ab&1,(e.ab>>1)&1,(unsigned long)e.rawPlus,(unsigned long)e.rawMinus,(unsigned long)e.edgesA,(unsigned long)e.edgesB,(unsigned long)e.invalid,(unsigned long)e.maxGap,(unsigned long)e.dropped,e.mode,e.background);
    }
    if (!strcmp(command, "encoder sound off")) ShellSounds::setEncoderEnabled(false);
    else if (!strcmp(command, "encoder sound on")) ShellSounds::setEncoderEnabled(true);
    else if (!strcmp(command, "encoder haptic off")) Keypad.setEncoderHaptics(false);
    else if (!strcmp(command, "encoder haptic on")) Keypad.setEncoderHaptics(true);
    else if (strcmp(command, "encoder status")) return false;

    Serial.printf("[ENCODER] sound=%s haptic=%s reset_reason=%d internal_free=%lu internal_min=%lu loop_stack_min=%lu\r\n",
                  ShellSounds::encoderEnabled() ? "ON" : "OFF",
                  Keypad.encoderHapticsEnabled() ? "ON" : "OFF", int(esp_reset_reason()),
                  (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned long)uxTaskGetStackHighWaterMark(nullptr));
    return true;
}
#endif

void pollKeys(bool ui) {
    const uint32_t now=millis();
#if CONFIG_IDF_TARGET_ESP32S3
    if(MatrixProbe::active()){for(int i=0;i<16&&S3Board::encoderPending();++i)S3Board::takeEncoderStep();return;}
    if(SleepService::armed())return;
#endif
    if(uint32_t(now-lastKeyPoll)<5)return;
    lastKeyPoll=now;
    for(int i=0;i<16&&Keypad.available(false)>0;++i){
#if CONFIG_IDF_TARGET_ESP32S3
        S3Board::pollEncoder();
        Keypad.setInputContext(screen==Screen::Terminal||(screen==Screen::Network&&NetworkApp::editing())?BPCInput::Context::Text:BPCInput::Context::Default);
        BPCInput::Event event;
        const bool received=Keypad.readInput(event);
        if(Keypad.lastRawEvent()){
            BoardDiagnostics::matrixEvent(Keypad.lastRawEvent(),Keypad.lastRow(),Keypad.lastCol());
            HardwareTest::matrix(Keypad.lastRawEvent(),Keypad.lastRow(),Keypad.lastCol());
            if(screen==Screen::Keyboard)KeyboardTest::matrix(Keypad.lastRawEvent());
        }
        if(received&&event.kind==BPCInput::Kind::ModeChanged){
            Serial.printf("[INPUT MODE] %s\r\n",Keypad.inputModeName());
            if(ui)header();oledDirty=true;dirty=true;
        }
        if(ui&&received&&!BoardDiagnostics::inputCapture()&&!BoardDiagnostics::activeTest()&&screen!=Screen::HardwareTest&&screen!=Screen::DeepSleep){
            if(event.source==BPCInput::Source::Encoder)ShellSounds::play(ShellSounds::Effect::Encoder);
        }
        if(screen==Screen::KeyboardGuide){if(ui&&received&&KeyboardGuide::input(event))go(Screen::KeyboardMenu);continue;}
        if(screen==Screen::Keyboard){if(ui&&received&&!BoardDiagnostics::inputCapture()&&KeyboardTest::input(event))go(Screen::KeyboardMenu);continue;}
        if(screen==Screen::Network){if(ui&&received&&NetworkApp::input(event))go(Screen::Settings);continue;}
        if(screen==Screen::DeepSleep){
            if(received&&event.pressed()&&event.key==KEY_ESC)go(Screen::Commands);
            continue;
        }
        if(BoardDiagnostics::inputCapture())continue;
        if(screen==Screen::HardwareTest){
            if(received)HardwareTest::input(event);
            if(!HardwareTest::active()){
                if(displaysReady())go(Screen::Settings);
                else {screen=Screen::Settings;pageFresh=dirty=oledDirty=true;}
            }
            continue;
        }
        if(ui&&received&&event.pressed()) {
            const KeyCode code=screen==Screen::Terminal?event.key:KeypadManager::legacyKey(screen==Screen::Keyboard?event.key:BPCInput::listKey(event));
            onKey(code);
            if (screen == Screen::Messenger) break;
        }
#else
        const KeyCode code=Keypad.getKey();
        if(ui&&code!=KEY_NONE)onKey(code);
#endif
        if(ui&&screen==Screen::Keyboard)dirty=true;
        oledDirty=true;
    }
}
void pollSerial(bool ui) {
    static bool cr=false,overflow=false;
    for(int i=0;i<64&&Serial.available();++i){
        const char ch=Serial.read();
        if(ch=='\r'||ch=='\n'){
            if(ch=='\n'&&cr){cr=false;continue;}cr=ch=='\r';
            Serial.print("\r\n");serialCommand[serialLength]=0;
            if(overflow)Serial.println("Command too long; discarded.");
            else if(serialLength){
                if(systemCommand(serialCommand)){}
                else
#if CONFIG_IDF_TARGET_ESP32S3
                if(SystemUI::serialCommand(serialCommand)||encoderCommand(serialCommand)){}
                else if((!strncmp(serialCommand,"diag ",5)?(ShellSounds::stop(),false):false)||BoardDiagnostics::command(serialCommand)){}
                else
#endif
                if(ui)processCommand(serialCommand);
                else Serial.println("Display unavailable/busy.");
            }
            serialLength=0;overflow=false;
        } else {
            cr=false;
            if(ch=='\b'||ch==127){if(!overflow&&serialLength){--serialLength;Serial.print("\b \b");}}
            else if(ch>=32&&ch<=126){
                if(serialLength<SERIAL_CHARS&&!overflow){serialCommand[serialLength++]=ch;Serial.write(uint8_t(ch));}
                else overflow=true;
            }
        }
    }
}
}             

void setup() {
    Serial.begin(115200);
#if CONFIG_IDF_TARGET_ESP32S3
    Serial.printf("\n[BOOT] reset_reason=%d\n", int(esp_reset_reason()));
    SleepStats::load();SleepService::bootRestore();
    Serial.printf("\nSTERN OS " BPC_SHELL_VERSION " / STERN OS DEVICE; Flash=%lu, PSRAM heap=%lu\n",
                  (unsigned long)ESP.getFlashChipSize(), (unsigned long)ESP.getPsramSize());
#else
    Serial.println("\nSTERN OS shell 0.4.1 / embedded boot animation");
#endif
    loadSettings();
    ClockService::begin();
    initDisplays();
#if CONFIG_IDF_TARGET_ESP32S3
    if (!displaysReady()) {
        Keypad.begin();BoardDiagnostics::begin();StatusLED::startupComplete();return;                                                    
    }
#endif
    const bool keypadOK = Keypad.begin();
#if CONFIG_IDF_TARGET_ESP32S3
    BoardDiagnostics::begin();
#endif
    mountSD();
    if(sdCardOK && !SDStore::recover())Serial.println("SD recovery needs attention: see WIFI_TRANSFER_START_RU.md");
    SDApps::scan();
    Serial.printf("Keyboard: %s at 0x%02X, SDA%d SCL%d\n", keypadOK ? "OK" : "missing",
                  Keypad.address(), Pins::KEYPAD_SDA, Pins::KEYPAD_SCL);
#if CONFIG_IDF_TARGET_ESP32S3
    Serial.printf("OLED: %s at 0x%02X via MCP23S17 GPA7/GPA6\n", oledOK ? "OK" : "missing", oledAddress);
#else
    Serial.printf("OLED: %s at 0x%02X, SDA32 SCL25\n", oledOK ? "OK" : "missing", oledAddress);
#endif
    Serial.printf("Flash: %lu; heap: %lu free of %lu bytes\n",
                  (unsigned long)ESP.getFlashChipSize(), (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)ESP.getHeapSize());
    logLine("SternOS shell " BPC_SHELL_VERSION " / Wi-Fi file transfer");
#if CONFIG_IDF_TARGET_ESP32S3
    logLine("Input Rev05: FN cycles DEFAULT / LETTERS / 123.");
    logLine("Open Terminal from the main menu.");
    logLine("Default SW20: Backspace; CTRL+SW20: Y.");
#else
    logLine("MENU opens terminal; TAB/ESC opens menu.");
#endif
    logLine("Image viewer: choose menu item or type img.");
                                                                           
                                                                   
    if (bootAnimation) showBootAnimation();
    prepareCanvas();
    tft.setTextWrap(false);
    SystemUI::setRedraw([]{refreshPage();header();oledDirty=true;});
    previousMillis = millis();
    uptimeMs = previousMillis;
    CommandMenu::begin(millis());
    go(Screen::Commands);
    header();
    paint();
    drawOled();
    SystemUI::poll();
#if CONFIG_IDF_TARGET_ESP32S3
    shellReady=displayVisible=true;
    StatusLED::startupComplete();
#endif
}

void loop() {
    SystemUI::Frame systemFrame;
#if CONFIG_IDF_TARGET_ESP32S3
    S3Board::poll();ShellSounds::poll();MatrixProbe::poll();BoardDiagnostics::poll();
    SleepService::poll();
    HardwareTest::poll(displaysReady()&&!BoardDiagnostics::visualActive());
    NetworkApp::poll(displaysReady()&&!BoardDiagnostics::visualActive());
    BatteryApp::poll(displaysReady()&&!BoardDiagnostics::visualActive());
    if (!displaysReady()) {
        displayVisible=false;
        if (screen == Screen::Messenger) Messenger::poll();
        pollKeys(false);pollSerial(false);
        if(screen==Screen::Transfer&&!Transfer::poll())screen=Screen::Commands;
        if(!shellReady&&S3Board::ready()&&S3Board::displaySupplyEnabled())ESP.restart();
        delay(2);return;
    }
    if(shellReady&&!displayVisible){
        initDisplays();
        if(!displaysReady()){delay(2);return;}
        displayVisible=true;
        HardwareTest::invalidate();
        if(screen==Screen::Transfer)Transfer::refreshDisplay();else {refreshPage();header();}
        oledDirty=true;
    }
    if(BoardDiagnostics::visualActive()){pollKeys(false);pollSerial(false);delay(2);return;}
    if(BoardDiagnostics::takeRedraw()){refreshPage();header();oledDirty=true;}
#if BPC_ENABLE_DIAGNOSTICS
    static uint32_t diagnosticSecond=0;
    if(screen==Screen::Diagnostics&&uint32_t(millis()-diagnosticSecond)>=1000){diagnosticSecond=millis();dirty=true;}
#endif
    static uint32_t powerRevision = 0;
    if (powerRevision != S3Board::power().revision) {
        powerRevision = S3Board::power().revision;
        oledDirty = true;
        if (screen == Screen::Power || screen == Screen::Info) dirty = true;
    }
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    if(appliedSettingsRevision!=SystemSettings::revision()){
     bool palette=theme!=SystemSettings::get().theme;loadSettings();SystemUI::invalidate();
     if(screen==Screen::Transfer){Transfer::setTheme(bright);if(palette)Transfer::refreshDisplay();}else {refreshPage();header();}
     oledDirty=true;
    }
#endif
    const uint32_t now = millis();
    uptimeMs += uint32_t(now - previousMillis);
    previousMillis = now;

    if (screen == Screen::Messenger) {
        if (!Messenger::poll()) go(Screen::Commands);
        delay(2);
        return;
    }

    pollKeys(true);
    if (screen == Screen::Messenger) return;
#if CONFIG_IDF_TARGET_ESP32S3
    static unsigned backendState=~0u;
    const unsigned currentBackend=unsigned(Keypad.backendMode())*8+unsigned(Keypad.gpioRecovery())*4+unsigned(Keypad.detectingBackend())*2+unsigned(Keypad.ready());
    if(currentBackend!=backendState){backendState=currentBackend;if(screen==Screen::KeyboardMenu)dirty=true;if(screen==Screen::Keyboard)KeyboardTest::invalidate();}
#endif


    const bool navigationScreen = screen == Screen::Home || screen == Screen::Settings ||
                                  (screen == Screen::Files && !fileDetail);
    if (repeatKey != KEY_NONE && navigationScreen) {
        const uint32_t repeatNow = millis();
        #if CONFIG_IDF_TARGET_ESP32S3
        if (!Keypad.isSwitchPressed(repeatKey==KEY_S?5:6)) repeatKey = KEY_NONE;
#else
        if (!Keypad.isPressed(repeatKey)) repeatKey = KEY_NONE;
#endif
        else if (repeatNow - lastRepeat >= 350) {
            navigate(repeatKey);
                                                               
            lastRepeat = repeatNow - 260;
        }
    }

    pollSerial(true);
    if (screen == Screen::Messenger) return;
#if CONFIG_IDF_TARGET_ESP32S3
    if(BoardDiagnostics::visualActive()){delay(2);return;}
#endif

    if (screen == Screen::Transfer && !Transfer::poll()) go(Screen::Commands);
    if (screen != Screen::Transfer && displayedSecond != uptimeMs / 1000) {
        displayedSecond = uptimeMs / 1000;
#if !CONFIG_IDF_TARGET_ESP32S3
        header();
#endif
        oledDirty = true;
    }
#if CONFIG_IDF_TARGET_ESP32S3
    SystemUI::theme(bright);
#endif
    if (screen == Screen::Commands && CommandMenu::tick(now,
        #if CONFIG_IDF_TARGET_ESP32S3
        Keypad.isSwitchPressed(5), Keypad.isSwitchPressed(6))) dirty = true;
    if(screen==Screen::EncoderCalibration&&uint32_t(now-calLastDraw)>=200){calLastDraw=now;dirty=true;}
    if(screen==Screen::KeyboardGuide)KeyboardGuide::poll();
    if(screen==Screen::Keyboard)KeyboardTest::poll();
#else
        Keypad.isPressed(KEY_S), Keypad.isPressed(KEY_X))) dirty = true;
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    const bool animatedList=screen==Screen::KeyboardMenu||screen==Screen::KeyboardConfirm||screen==Screen::Settings||screen==Screen::Home||(screen==Screen::Files&&!fileDetail&&fileCount>0);
    const bool animationDue=uint32_t(now-lastAnimationFrame)>=FRAME_MS;
    if(animatedList&&animationDue){auto& state=screen==Screen::KeyboardConfirm?keyboardConfirmWheel:screen==Screen::KeyboardMenu?keyboardWheel:screen==Screen::Settings?settingsWheel:screen==Screen::Files?filesWheel:homeWheel;bool moving=state.moving();state.animate();if(moving)dirty=true;}
#else
    const bool animatedList = canvasReady && (screen == Screen::Home ||
        (screen == Screen::Files && !fileDetail && rootOpenOK && fileCount > 0));
    const bool animationDue = uint32_t(now - lastAnimationFrame) >= FRAME_MS;
    if (animatedList && animationDue &&
        (screen == Screen::Home ? homeMotion.moving : filesMotion.moving)) dirty = true;
#endif
    if (dirty && (!animatedList || pageFresh || animationDue)) {
        paint();
        lastAnimationFrame = now;
    }
    if (oledDirty && now - lastOledDraw >= 60) drawOled();
    if (screen == Screen::Terminal) {
#if CONFIG_IDF_TARGET_ESP32S3
        const int x = 94 + commandPosition * 6;
#else
        const int x = 94 + commandLength * 6;
#endif
        const bool on = (now / 500) % 2;
        if (x != cursorDrawnX || on != cursorDrawnOn) {
            if (cursorDrawnX >= 0 && cursorDrawnX != x)
                tft.drawFastHLine(cursorDrawnX, 216, 6, TFT_BLACK);
            tft.drawFastHLine(x, 216, 6, on ? bright : TFT_BLACK);
            cursorDrawnX = x; cursorDrawnOn = on;
        }
    }
    delay(2);
}
