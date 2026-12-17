#include "system_settings.h"
#include "app_keyboard_console.h"
#include "clock_service.h"
#include "display_transfer.h"
#include <Arduino.h>
#include <strings.h>
#include "hardware.h"
#include "keypad.h"
#include "app_boot.h"
#include "image_decode.h"
#include "ui_motion.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "wheel_menu.h"
#include "system_settings.h"
#endif
#include "ui_theme.h"

namespace {
constexpr int MAX_IMAGES = 64, PATH_SIZE = 128, VISIBLE = 10, ROW_H = 14;
uint16_t bright = 0xFE60, muted = 0x9300;
void loadTheme() {
    const auto& theme = UITheme::load();
    muted = theme.dim; bright = theme.light;
}
char paths[MAX_IMAGES][PATH_SIZE] = {};
char imageError[104] = {}, returnError[104] = {};
int imageCount = 0;
#if CONFIG_IDF_TARGET_ESP32S3
ClassicList::State imageWheel;int& selected=imageWheel.cursor;
#else
int selected=0;
#endif
bool viewing = false, limited = false, returnReady = false, spriteReady = false;
const char* directory = "/images";
TFT_eSprite listCanvas(&tft);
KeyCode repeatKey = KEY_NONE;
uint32_t lastRepeat = 0;
ListMotion listMotion;
constexpr uint32_t FRAME_MS = 30;
uint32_t lastListFrame = 0;
bool listDirty = false;
bool oledListDirty = false;

const char* basenameOf(const char* path) {
    const char* slash = strrchr(path, '/'); return slash ? slash + 1 : path;
}
void text(int x, int y, const char* value, uint16_t colour = bright) {
    tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(colour, TFT_BLACK);
    tft.setCursor(x, y); tft.print(value);
}
void wrapped(int y, const char* value) {
    for (size_t offset = 0; value[offset] && y <= 195; y += 12) {
        char line[49]; const size_t count = min(size_t(48), strlen(value + offset));
        memcpy(line, value + offset, count); line[count] = 0; text(12, y, line); offset += count;
    }
}
void oledStatus(const char* state) {
    if (!oledOK) return;
    display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0); display.print("VIEWER ");display.println(Keypad.inputModeName()); display.println(state);
    char name[22]; strlcpy(name, imageCount ? basenameOf(paths[selected]) : "No images", sizeof(name));
    display.println(name); display.print("ESC: back / shell"); display.display();
}
bool imageExtension(const char* name) {
    const char* dot = strrchr(name, '.');
    return dot && (!strcasecmp(dot, ".raw") || !strcasecmp(dot, ".bmp"));
}
void scan() {
    imageCount = selected = 0; limited = false;
    if (!sdCardOK) return;
    File root = SD.open("/images"); directory = "/images";
    if (!root || !root.isDirectory()) { root.close(); root = SD.open("/"); directory = "/"; }
    if (!root || !root.isDirectory()) return;
    for (File file = root.openNextFile(); file; file = root.openNextFile()) {
        if (!file.isDirectory() && imageExtension(file.name())) {
            const char* name = basenameOf(file.name());
            const size_t size = strlen(directory) + strlen(name) + 2;
            if (imageCount >= MAX_IMAGES || size > PATH_SIZE) limited = true;
            else {
                snprintf(paths[imageCount++], PATH_SIZE, "%s%s%s", directory,
                         strcmp(directory, "/") ? "/" : "", name);
            }
        }
        file.close(); delay(1);
    }
    root.close();
                                                                       
    for (int i = 1; i < imageCount; ++i) {
        char item[PATH_SIZE]; strlcpy(item, paths[i], sizeof(item)); int j = i;
        while (j > 0 && strcasecmp(paths[j - 1], item) > 0) {
            memcpy(paths[j], paths[j - 1], PATH_SIZE); --j;
        }
        memcpy(paths[j], item, PATH_SIZE);
    }
}
void drawRows() {
#if CONFIG_IDF_TARGET_ESP32S3
WheelMenu::draw(imageWheel,imageCount,[](int i){return basenameOf(paths[i]);},bright,SystemSettings::get().menuSize,0,24,320,216,"IMAGES");
#else

    if (spriteReady) {
        listMotion.sample(millis());
        const int offset = (listMotion.offset + 128) / 256;
        const int highlight = (listMotion.focus + 128) / 256 - offset;
        listCanvas.resetViewport();
        listCanvas.fillSprite(0);
                                                                             
                                                                        
        for (int pass = 0; pass < 2; ++pass) {
            const int top = pass ? max(0, highlight) : 0;
            const int bottom = pass ? min(VISIBLE * ROW_H, highlight + ROW_H) : VISIBLE * ROW_H;
            if (bottom <= top) continue;
            listCanvas.setViewport(0, top, 304, bottom - top, false);
            if (pass) listCanvas.fillRect(0, top, 304, bottom - top, 1);
            listCanvas.setTextColor(pass ? 0 : 1, pass ? 1 : 0);
            for (int index = max(0, offset / ROW_H); index < imageCount; ++index) {
                const int y = index * ROW_H - offset;
                if (y >= VISIBLE * ROW_H) break;
                if (y + ROW_H <= 0) continue;
                listCanvas.setCursor(4, y + 3);
                char name[49]; strlcpy(name, basenameOf(paths[index]), sizeof(name));
                listCanvas.print(name);
            }
        }
        listCanvas.resetViewport();
        DisplayTransfer::push(listCanvas,8,59,0,0,304,144);
    } else {
                                                                             
        const int first = max(0, selected - VISIBLE + 1);
        for (int row = 0; row < VISIBLE; ++row) {
            const int index = first + row, y = 59 + row * ROW_H;
            const bool active = index == selected;
            tft.fillRect(8, y, 304, ROW_H, active ? bright : TFT_BLACK);
            if (index >= imageCount) continue;
            tft.setTextColor(active ? TFT_BLACK : bright, active ? bright : TFT_BLACK);
            tft.setCursor(12, y + 3);
            char name[49]; strlcpy(name, basenameOf(paths[index]), sizeof(name)); tft.print(name);
        }
    }
    char counter[24]; snprintf(counter, sizeof(counter), "%02d / %02d", imageCount ? selected + 1 : 0, imageCount);
    text(250, 35, counter, muted);

#endif
}
void showList() {
    SystemUI::imageFullscreen(false);
#if CONFIG_IDF_TARGET_ESP32S3
viewing=false;repeatKey=KEY_NONE;imageWheel.reset(selected);listDirty=oledListDirty=false;lastListFrame=millis();
 WheelMenu::draw(imageWheel,imageCount,[](int i){return basenameOf(paths[i]);},bright,SystemSettings::get().menuSize,0,24,320,216,"IMAGES","",!sdCardOK?"NO MICROSD":!imageCount?"NO IMAGES / R RESCAN":"");
 oledStatus("S/X select ENTER view");
#else

    viewing = false; repeatKey = KEY_NONE;
    listMotion.reset(selected, ROW_H, VISIBLE);
    listDirty = oledListDirty = false; lastListFrame = millis();
    tft.fillScreen(TFT_BLACK);SystemUI::invalidate(); tft.drawRect(0, 0, 320, 240, muted);
    #if CONFIG_IDF_TARGET_ESP32S3
    text(10, 25, "IMAGE VIEWER");
#else
    text(10, 10, "IMAGE VIEWER");
#endif
    text(10, 35, directory, muted);
    tft.drawFastHLine(8, 49, 304, muted);
    if (!sdCardOK) {
        text(12, 80, "No SD card. Insert card, then press R.");
    } else if (!imageCount) {
        text(12, 80, "No .raw or .bmp images found.");
        text(12, 100, "Copy 320x240 images into /images.", muted);
    } else drawRows();
    if (limited) text(12, 204, "First 64 images / path limit 127 bytes", muted);
    text(10, 216, "S/X move  ENTER view  R rescan", muted);
    text(10, 229, "ESC returns to shell", muted);
    text(180,229,Keypad.inputModeName(),muted);
    oledStatus("S/X select ENTER view");

#endif
}
bool readAt(void* context, uint32_t offset, uint8_t* data, size_t size) {
    File& file = *static_cast<File*>(context);
    return (file.position() == offset || file.seek(offset)) && file.read(data, size) == size;
}
void pushRow(void*, int y, const uint16_t* pixels, int width) {
    tft.pushImage(0, y, width, 1, const_cast<uint16_t*>(pixels));
    if ((y & 15) == 0) delay(1);
}
void showImage() {
#if CONFIG_IDF_TARGET_ESP32S3
    WheelMenu::leave();
#endif
    if (!imageCount) return;
    SystemUI::imageFullscreen(true);
    tft.resetViewport();tft.fillScreen(TFT_BLACK);
    viewing = true; repeatKey = KEY_NONE; listDirty = oledListDirty = false; imageError[0] = 0;
    oledStatus("ENC/Z/C image ESC:list");
    File file = SD.open(paths[selected], FILE_READ);
    bool ok = bool(file) && !file.isDirectory();
    if (ok) {
        ImageDecode::Input input{&file, uint32_t(file.size()), readAt};
        ImageDecode::Output output{nullptr, pushRow};
        const char* dot = strrchr(paths[selected], '.');
        const bool oldSwap = tft.getSwapBytes(); tft.setSwapBytes(true);
                                                                           
                                                                          
        ok = !strcasecmp(dot, ".raw") ? ImageDecode::raw(input, output, imageError, sizeof(imageError)) :
                                            ImageDecode::bmp(input, output, imageError, sizeof(imageError));
        tft.setSwapBytes(oldSwap);
    } else strlcpy(imageError, "Cannot open image / SD removed?", sizeof(imageError));
    file.close();SystemUI::invalidate();
    if (!ok) {
        SystemUI::imageFullscreen(false);
        Serial.printf("Image error: %s / %s\n", paths[selected], imageError);
        tft.fillScreen(TFT_BLACK);SystemUI::invalidate(); text(12, 30, "Cannot display image");
        wrapped(70, imageError); text(12, 216, "Z/C next image  ESC returns to list", muted);
        oledStatus("Image error / ESC:list");
    }
}
void moveImage(int delta) {
    if (!imageCount) return;
    const int next = (selected + delta % imageCount + imageCount) % imageCount;
    if (next != selected) { selected = next; showImage(); }
}
void exitViewer() {
    if (!AppBoot::returnToShell(returnError, sizeof(returnError))) {
        SystemUI::imageFullscreen(false);
        tft.fillScreen(TFT_BLACK);SystemUI::invalidate(); wrapped(70, returnError); oledStatus("Return failed");
    }
}
void onKey(KeyCode key) {
    if (key == KEY_MENU) { exitViewer(); return; }
    if (!returnReady) return;
    if (key == KEY_ESC) { if (viewing) showList(); else exitViewer(); return; }
    if (viewing) {
        if ((key == KEY_Z || key == KEY_C) && imageCount) {
            moveImage(key == KEY_Z ? -1 : 1);
        }
    } else if (key == KEY_S || key == KEY_X) {
#if CONFIG_IDF_TARGET_ESP32S3
        imageWheel.step(key==KEY_S?-1:1,imageCount);listDirty=oledListDirty=true;
#else
        const int next = constrain(selected + (key == KEY_S ? -1 : 1), 0, max(0, imageCount - 1));
        if (next != selected) {
            selected = next;
            if (spriteReady) listMotion.target(selected, ROW_H, VISIBLE, millis());
            else listMotion.reset(selected, ROW_H, VISIBLE);
            listDirty = oledListDirty = true;
        }
#endif
        repeatKey = key; lastRepeat = millis();
    } else if (key == KEY_ENTER) showImage();
    else if (key == KEY_R) { mountSD(); scan(); showList(); }
}
}

void setup() {

#if CONFIG_IDF_TARGET_ESP32S3
 ClockService::begin();
#endif
    Serial.begin(115200);
                                                                             
    returnReady = AppBoot::armShellReturn(returnError, sizeof(returnError));
    loadTheme();
#if CONFIG_IDF_TARGET_ESP32S3
    Serial.printf("STERN image viewer 1.1.11-s3 / return to app0: %s\n", returnReady ? "armed" : returnError);
#else
    Serial.printf("STERN image viewer 1.0.2 / return to app0: %s\n", returnReady ? "armed" : returnError);
#endif
    SystemSettings::useApplicationSettings("bpc-images");
    initDisplays();
#if CONFIG_IDF_TARGET_ESP32S3
    if (!displaysReady()) { Serial.println("Display unavailable; reset to return to shell"); return; }
#endif
    Keypad.begin(); Keypad.setInputContext(BPCInput::Context::Default); mountSD();
    listCanvas.setColorDepth(4);
    spriteReady = listCanvas.createSprite(304, 144) != nullptr;
    if (spriteReady) {
        listCanvas.setPaletteColor(0, TFT_BLACK); listCanvas.setPaletteColor(1, bright);
        listCanvas.setTextFont(1); listCanvas.setTextSize(1); listCanvas.setTextWrap(false, false);
    }
    if (!returnReady) { tft.fillScreen(TFT_BLACK);SystemUI::invalidate(); wrapped(60, returnError); return; }
    scan(); showList();
}

void loop() {
    SystemUI::Frame systemFrame;
#if CONFIG_IDF_TARGET_ESP32S3
    AppKeyboardConsole::poll([](char key){if(key=='q')exitViewer();else if(key=='r'&&returnReady){mountSD();scan();showList();}});
#endif
    SystemUI::setRedraw([]{if(viewing)showImage();else showList();});
#if CONFIG_IDF_TARGET_ESP32S3
    static bool lidWasClosed=false;
    if (!displaysReady()) { lidWasClosed=true;delay(20);return; }
    if(lidWasClosed){initDisplays();if(!displaysReady()){delay(20);return;}lidWasClosed=false;if(viewing)showImage();else showList();}
#endif
    for (int i = 0; i < 16 && Keypad.available() > 0; ++i) {
#if CONFIG_IDF_TARGET_ESP32S3
        BPCInput::Event event;
        if(!Keypad.readInput(event))continue;
        if(event.kind==BPCInput::Kind::ModeChanged){
            oledStatus(viewing?"ENC/Z/C image ESC:list":"S/X list ENTER view");
            continue;
        }
        if(!event.pressed())continue;
        if(event.source==BPCInput::Source::Encoder){
            if(viewing)moveImage(event.delta);
            else{imageWheel.step(event.delta,imageCount);listDirty=oledListDirty=true;}
        }else onKey(KeypadManager::legacyKey(event.key));
#else
        const KeyCode key = Keypad.getKey(); if (key != KEY_NONE) onKey(key);
#endif
    }
    if (!viewing && returnReady && repeatKey != KEY_NONE) {
        const uint32_t now = millis();
        if (!Keypad.isPressed(repeatKey)) repeatKey = KEY_NONE;
        else if (uint32_t(now - lastRepeat) >= 350) {
            const KeyCode key = repeatKey; onKey(key); lastRepeat = now - 260;
        }
    }
#if !CONFIG_IDF_TARGET_ESP32S3
    if (Serial.available()) {
        const char key = Serial.read();
        if (key == 'q') exitViewer(); else if (key == 'r' && returnReady) { mountSD(); scan(); showList(); }
    }
#endif
    const uint32_t now = millis();
#if CONFIG_IDF_TARGET_ESP32S3
    if(!viewing&&returnReady&&imageCount&&(listDirty||imageWheel.moving())&&uint32_t(now-lastListFrame)>=FRAME_MS){imageWheel.animate();drawRows();listDirty=false;lastListFrame=now;}
    if(!viewing&&returnReady&&oledListDirty&&!imageWheel.moving()){oledStatus("S/X select ENTER view");oledListDirty=false;}
#else
    if (!viewing && returnReady && imageCount && (listDirty || listMotion.moving) &&
        uint32_t(now - lastListFrame) >= FRAME_MS) {
        drawRows(); listDirty = false; lastListFrame = now;
    }
                                                                         
    if (!viewing && returnReady && oledListDirty && !listMotion.moving) {
        oledStatus("S/X select ENTER view"); oledListDirty = false;
    }
#endif
    delay(2);
}
