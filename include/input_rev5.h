#pragma once
#include <stdint.h>
#include <stddef.h>
#include "key_codes.h"

                                                                        
                                                                   
                                                                       
namespace BPCInput {
constexpr uint16_t API_VERSION = 0x0100;
enum class Context : uint8_t { Default, Text };
enum class Mode : uint8_t { Default, Letters, Numbers };
enum class Kind : uint8_t { None, Press, Release, ModeChanged };
enum class Source : uint8_t { Matrix, Encoder };
enum Modifier : uint8_t { Shift=1, Ctrl=2 };
struct Event {
    Kind kind=Kind::None;
    Source source=Source::Matrix;
    KeyCode key=KEY_NONE;
    char text=0;
    uint8_t modifiers=0;
    uint8_t sw=0xFF, row=0xFF, col=0xFF;
    int8_t delta=0;
    Mode mode=Mode::Default;
    bool pressed() const { return kind==Kind::Press; }
};
                                                                           
                                                                         
inline KeyCode listKey(const Event& e){if(e.source==Source::Matrix){if(e.sw==5)return KEY_UP;if(e.sw==6)return KEY_DOWN;}return e.key;}
inline const char* modeName(Mode mode) {
    return mode==Mode::Letters?"LETTERS":mode==Mode::Numbers?"123":"DEFAULT";
}
inline KeyCode legacyKey(KeyCode k) {
    return k==KEY_UP?KEY_S:k==KEY_DOWN?KEY_X:k==KEY_LEFT?KEY_Z:k==KEY_RIGHT?KEY_C:k;
}
class Engine {
public:
    void reset() {
        _mode=Mode::Default;_context=Context::Default;
        for(unsigned i=0;i<24;++i){_held[i]=false;_binding[i]=KEY_NONE;_pressMode[i]=Mode::Default;_pressContext[i]=Context::Default;}
    }
    void clearHeld() { for(unsigned i=0;i<24;++i){_held[i]=false;_binding[i]=KEY_NONE;_pressMode[i]=Mode::Default;_pressContext[i]=Context::Default;} }
    void setContext(Context c) { _context=c; }
    Context context() const { return _context; }
    Mode mode() const { return _mode; }
    bool held(uint8_t sw) const { return sw<24&&sw!=11&&_held[sw]; }
    bool shift() const { return held(19); }
    bool ctrl() const { return held(3); }
    bool fn() const { return held(7); }                                             
    bool pressed(KeyCode k) const {
        for(unsigned i=0;i<24;++i)if(logicallyHeld(i)&&_binding[i]==k)return true;
        return false;
    }
    bool legacyPressed(KeyCode k) const {
        for(unsigned i=0;i<24;++i)if(logicallyHeld(i)&&legacyKey(_binding[i])==k)return true;
        return false;
    }
    static KeyCode physicalKey(uint8_t sw) {
        static const KeyCode keys[24]={
            KEY_Q,KEY_A,KEY_Z,KEY_CTRL, KEY_W,KEY_S,KEY_X,KEY_FN,
            KEY_E,KEY_D,KEY_C,KEY_NONE, KEY_R,KEY_F,KEY_V,KEY_SPACE,
            KEY_T,KEY_G,KEY_B,KEY_SHIFT, KEY_Y,KEY_ENTER,KEY_H,KEY_N
        };
        return sw<24?keys[sw]:KEY_NONE;
    }
    bool feedFIFO(uint8_t raw,Event& e) {
        e=Event();const unsigned id=raw&0x7F;
        if(id<1||id>80)return false;
        const unsigned row=(id-1)/10,col=(id-1)%10;
        if(row>=4||col>=6)return false;
        return feedSwitch(uint8_t(col*4+row),(raw&0x80)!=0,e);
    }
    bool feedSwitch(uint8_t sw,bool down,Event& e) {
        e=Event();
        if(sw>=24||sw==11||_held[sw]==down)return false;
        _held[sw]=down;
        e.sw=sw;e.row=sw%4;e.col=sw/4;
        e.modifiers=(shift()?Shift:0)|(ctrl()?Ctrl:0);
        e.mode=_mode;
        if(!down) {
            e.kind=Kind::Release;e.key=_binding[sw];_binding[sw]=KEY_NONE;
            return e.key!=KEY_NONE;
        }
                                                                                     
        if(sw==7) {
            _mode=_mode==Mode::Default?Mode::Letters:_mode==Mode::Letters?Mode::Numbers:Mode::Default;
            e.mode=_mode;e.kind=Kind::ModeChanged;e.key=KEY_FN;_binding[sw]=KEY_FN;
            return true;
        }
        _pressMode[sw]=_mode;_pressContext[sw]=_context;
        e.kind=Kind::Press;
        if(sw==3||sw==19||sw==21||sw==15) {
            e.key=physicalKey(sw);if(sw==15)e.text=' ';
        } else if(_mode==Mode::Numbers) {
            static const char digits[24]={
                '1','7','[',0, '2','8',']',0, '3','9',';',0,
                '4','0','\'',0, '5','-',',',0, '6',0,'=','.'
            };
            static const char shifted[24]={
                '!','&','{',0, '@','*','}',0, '#','(',':',0,
                '$',')','"',0, '%','_','<',0, '^',0,'+','>'
            };
            e.key=KEY_CHAR;e.text=shift()?shifted[sw]:digits[sw];
        } else if(_mode==Mode::Letters) {
            static const KeyCode letters[24]={
                KEY_ESC,KEY_TAB,KEY_LEFT,KEY_CTRL, KEY_W,KEY_UP,KEY_DOWN,KEY_FN,
                KEY_U,KEY_D,KEY_RIGHT,KEY_NONE, KEY_I,KEY_J,KEY_V,KEY_SPACE,
                KEY_O,KEY_K,KEY_B,KEY_SHIFT, KEY_P,KEY_ENTER,KEY_L,KEY_M
            };
            e.key=letters[sw];e.text=letter(e.key);
        } else {
            e.key=physicalKey(sw);
            if(sw==20) {
                                                                                   
                if(ctrl()){e.key=KEY_Y;e.text='y';e.modifiers&=uint8_t(~Ctrl);}
                else e.key=KEY_BACK;
            } else if(_context==Context::Default) {
                if(sw==0)e.key=KEY_ESC;
                else if(sw==1)e.key=KEY_TAB;
                else if(sw==5)e.key=KEY_UP;
                else if(sw==6)e.key=KEY_DOWN;
                else if(sw==2)e.key=KEY_LEFT;
                else if(sw==10)e.key=KEY_RIGHT;
            }
            if(!e.text)e.text=letter(e.key);
        }
        if(e.text>='a'&&e.text<='z'&&shift())e.text=char(e.text-'a'+'A');
                                                                     
                                                                               
        if((e.modifiers&Ctrl)&&e.key!=KEY_SPACE)e.text=0;
        _binding[sw]=e.key;
        return e.key!=KEY_NONE;
    }
    bool encoder(int delta,Event& e) const {
        e=Event();if(!delta)return false;
        e.kind=Kind::Press;e.source=Source::Encoder;e.delta=delta>0?1:-1;
        e.mode=_mode;e.modifiers=(shift()?Shift:0)|(ctrl()?Ctrl:0);
        e.key=_context==Context::Text?(delta>0?KEY_RIGHT:KEY_LEFT):(delta>0?KEY_DOWN:KEY_UP);
        return true;
    }
private:
    Context _context=Context::Default;
    Mode _mode=Mode::Default;
    bool _held[24]={};
    Mode _pressMode[24]={};
    Context _pressContext[24]={};
    bool logicallyHeld(unsigned sw) const {
        return _held[sw]&&((sw==3||sw==7||sw==19)||(_pressMode[sw]==_mode&&_pressContext[sw]==_context));
    }
    KeyCode _binding[24]={};                                                                            
    static char letter(KeyCode key) {
        switch(key) {
        case KEY_Q:return 'q';case KEY_W:return 'w';case KEY_E:return 'e';case KEY_R:return 'r';
        case KEY_T:return 't';case KEY_Y:return 'y';case KEY_U:return 'u';case KEY_I:return 'i';
        case KEY_O:return 'o';case KEY_P:return 'p';case KEY_A:return 'a';case KEY_S:return 's';
        case KEY_D:return 'd';case KEY_F:return 'f';case KEY_G:return 'g';case KEY_H:return 'h';
        case KEY_J:return 'j';case KEY_K:return 'k';case KEY_L:return 'l';case KEY_Z:return 'z';
        case KEY_X:return 'x';case KEY_C:return 'c';case KEY_V:return 'v';case KEY_B:return 'b';
        case KEY_N:return 'n';case KEY_M:return 'm';default:return 0;
        }
    }
};
}
