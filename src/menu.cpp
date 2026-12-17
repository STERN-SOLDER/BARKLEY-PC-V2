#include "display_transfer.h"
                                                                                             
                                                                       
                                                                              
#include "menu.h"
#include "sd_apps.h"
#include "diagnostics_config.h"
#include "classic_list.h"
#include "system_settings.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "wheel_menu.h"
#endif

namespace CommandMenu {
namespace {
struct Entry { const char* label; const char* command; };
const Entry items[] = {
                                                                    
                                                                            
    {"Files", "ls"}, {"Terminal", "terminal"},
    {"Preference", "gui"},
#if !CONFIG_IDF_TARGET_ESP32S3
    {"Keyboard test", "keys"},
#endif
    {"Wi-Fi transfer", "wifi"}, {"Messenger", "chat"}
#if CONFIG_IDF_TARGET_ESP32S3
    , {"Deep sleep", "sleep"}
#endif
};
constexpr int BASE_COUNT = sizeof(items) / sizeof(items[0]);
const char* appLabel(const SDApps::App* app) {
    if (!app) return "Application";
                                                                              
    const Entry names[] = {
        {"Music", "mp3_player"}, {"Video player", "video_player"}, {"GBA games", "gba_player"}, {"Image viewer", "images"}, {"NES emulator", "nes"},
        {"Text editor", "editor"}, {"Game of Life", "life"},
        {"Dino", "dino"}, {"Donut", "donut"},
        {"Oscilloscope", "osc"}, {"Mouth", "mouth"}
    };
    for (const auto& name : names) {
        if (!strcmp(app->id, name.command)) return name.label;
    }
    return app->label;
}
int total() { return BASE_COUNT + SDApps::count(); }
const char* itemLabel(int index) {
    if (index < BASE_COUNT) {
#if CONFIG_IDF_TARGET_ESP32S3
        if(!strcmp(items[index].command,"haptics"))return SystemSettings::hapticsEnabled()?"Vibration ON":"Vibration OFF";
#endif
        return items[index].label;
    }
    return appLabel(SDApps::get(index - BASE_COUNT));
}

constexpr uint32_t FRAME_MS = 30, REPEAT_DELAY = 400;
constexpr int REPEAT_START = 100, REPEAT_MIN = 30, REPEAT_ACCEL = 8;
constexpr int ROW_H = 30;
ClassicList::State list;
int& cursor=list.cursor;
float& scrollPos=list.position;float& scrollVel=list.velocity;
uint32_t lastFrame = 0, repeatNext = 0;
KeyCode repeatKey = KEY_NONE;
int repeatInterval = REPEAT_START;
bool redraw = true;

void step(bool up) {list.step(up?-1:1,total());redraw=true;}
bool springStep(){return list.animate();}
template<class G> void frame(G& g,int x,int y,uint16_t active,uint16_t inactive,uint8_t size){
 ClassicList::frame(g,list,total(),itemLabel,x,y,active,inactive,size);
}
}             

void begin(uint32_t now) {
    list.reset();
    resume(now);
}

void resume(uint32_t now) {
    if(cursor>=total())cursor=0;
    scrollPos = float(cursor); scrollVel = 0;
    repeatKey = KEY_NONE; repeatInterval = REPEAT_START;
    lastFrame = now; redraw = true;
}

Result handleKey(KeyCode key, uint32_t now) {
    if (key == KEY_ESC) return Result::Cancel;
    if (key == KEY_ENTER) return Result::Execute;
    if (key == KEY_S || key == KEY_X) {
        step(key == KEY_S);
        repeatKey = key; repeatNext = now + REPEAT_DELAY;
        repeatInterval = REPEAT_START;
    }
    return Result::None;
}

bool tick(uint32_t now, bool upHeld, bool downHeld) {
    if (!upHeld && !downHeld) repeatKey = KEY_NONE;
    else {
        const KeyCode held = upHeld ? KEY_S : KEY_X;
        if (held != repeatKey) {
            repeatKey = held; repeatNext = now + REPEAT_DELAY;
            repeatInterval = REPEAT_START;
        } else if (int32_t(now - repeatNext) >= 0) {
            step(held == KEY_S);
            repeatNext = now + repeatInterval;
            repeatInterval = max(REPEAT_MIN, repeatInterval - REPEAT_ACCEL);
        }
    }
    if (uint32_t(now - lastFrame) < FRAME_MS) return false;
    lastFrame = now;
    const bool wasMoving = scrollPos != float(cursor) || scrollVel != 0;
    const bool moving = springStep();
    const bool needed = redraw || wasMoving;
    redraw = moving;
    return needed;
}

const char* selection() {
    if(cursor<BASE_COUNT)return items[cursor].command;
    const auto* a=SDApps::get(cursor-BASE_COUNT);static char command[32];
    snprintf(command,sizeof(command),"sd:%s",a?a->id:"");return command;
}
const char* label() { return itemLabel(cursor); }
int selectedIndex() { return cursor; }
int count() { return total(); }

void draw(TFT_eSPI& tft, TFT_eSprite* buffer, uint16_t bright, uint16_t muted, uint8_t textSize) {
#if CONFIG_IDF_TARGET_ESP32S3
WheelMenu::draw(list,total(),itemLabel,bright,textSize);
#else

    if (buffer) {
        buffer->resetViewport(); buffer->fillSprite(0);
        buffer->setPaletteColor(0, TFT_BLACK);
        buffer->setPaletteColor(1, bright); buffer->setPaletteColor(2, muted);
        buffer->setTextFont(1); buffer->setTextWrap(false, false);
        frame(*buffer, 0, 0, 1, 2, textSize);
        DisplayTransfer::push(*buffer,1,TOP,0,0,318,HEIGHT);
    } else {
                                                                
        scrollPos = float(cursor); scrollVel = 0;
        tft.fillRect(1, TOP, 318, HEIGHT, TFT_BLACK);
        tft.setViewport(1, TOP, 318, HEIGHT, false);
        tft.setTextFont(1); tft.setTextWrap(false, false);
        frame(tft, 1, TOP, bright, muted, textSize);
        tft.resetViewport();
    }

#endif
}
}                         
