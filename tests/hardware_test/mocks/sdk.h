#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <cassert>
#include <algorithm>
#include "input_rev5.h"
inline size_t strlcpy(char* d,const char* s,size_t n){size_t len=strlen(s);if(n){size_t k=std::min(len,n-1);memcpy(d,s,k);d[k]=0;}return len;}
using std::min;using std::max;
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define CONFIG_IDF_TARGET_ESP32S3 1
extern uint32_t nowMs;extern bool hallHigh,mcpReady,powered,transferActive,amp,vibration;
extern uint32_t heldMask;extern bool oledAck,failMemory;extern unsigned oledWrites;extern std::vector<void*> allocations;
extern unsigned ampOn,vibOn,ledWrites,gfxWrites,driverInstalls,driverUninstalls,btInitCount,btDeinitCount;
extern bool i2sFail;extern int wifiMode,wifiResults,btStatus,blueStatus,bleInitError;extern std::string output;
inline uint32_t millis(){return nowMs;}
inline int digitalRead(int p){if(p==16)return hallHigh;if(p==17)return LOW;return HIGH;}
inline void pinMode(int p,int mode){assert(p==15&&mode==INPUT);}
inline uint32_t analogReadMilliVolts(int){return 1000;}
inline void yield(){}
struct SerialMock {
 void println(const char* s=""){output+=s;output+="\r\n";}
 template<class...T>void printf(const char* f,T...args){char b[1024];snprintf(b,sizeof(b),f,args...);output+=b;}
};extern SerialMock Serial;
struct EspMock {const char* getChipModel(){return "ESP32-S3";}uint32_t getFlashChipSize(){return 33554432;}uint32_t getPsramSize(){return 16774755;}uint32_t getFreePsram(){return 16000000;}uint32_t getCpuFreqMHz(){return 240;}};extern EspMock ESP;
struct TwoWire {uint8_t address;void beginTransmission(uint8_t a){address=a;}uint8_t endTransmission(bool){return address==0x34||address==0x36||address==0x75?0:2;}};extern TwoWire Wire;
#define TFT_RED 0xf800
#define TFT_GREEN 0x7e0
#define TFT_BLUE 0x1f
#define TFT_WHITE 0xffff
#define TFT_BLACK 0
#define SSD1306_WHITE 1
#define SSD1306_SWITCHCAPVCC 2
inline bool spriteFail=false;inline unsigned paletteDraws=0;inline std::string highlight;
struct Gfx {
 bool palette=false;int fg=0,bg=0;
 void color(int c){if(palette){assert(c>=0&&c<16);if(c)++paletteDraws;}}

 void touch(){assert(powered);++gfxWrites;}
 void fillRect(int,int,int,int,int c){touch();color(c);}void setTextFont(int){touch();}void setTextSize(int){touch();}
 void setTextColor(int f,int b=0){touch();color(f);color(b);fg=f;bg=b;}void setCursor(int,int){touch();}void print(const char* s){touch();output+=s;if(palette&&fg==0&&bg!=0)highlight=s;}
 template<class T>void print(T v){touch();output+=std::to_string(v);}
 void println(const char* s){print(s);output+="\n";}
 void setTextWrap(bool,bool=false){touch();}void setViewport(int,int,int,int,bool=true){touch();}void resetViewport(){touch();}
 void drawRoundRect(int,int,int,int,int,int c){touch();color(c);}void fillRoundRect(int,int,int,int,int,int c){touch();color(c);}
 void drawLine(int,int,int,int,int c){touch();color(c);}
 void drawCircle(int,int,int,int){touch();}void drawFastVLine(int,int,int,int){touch();}
 bool begin(int,uint8_t,bool,bool){return oledAck;}
 void clearDisplay(){touch();}void drawRect(int,int,int,int,int){touch();}void drawFastHLine(int,int,int,int){touch();}
};
using TFT_eSPI=Gfx;
struct TFT_eSprite: Gfx {
 TFT_eSprite(Gfx*){}void setColorDepth(int n){palette=n==4;}void* createSprite(int,int){return spriteFail?nullptr:this;}void fillSprite(int c){color(c);touch();}
 void setPaletteColor(int,int){}void deleteSprite(){}bool pushSprite(int,int,int,int,int,int){touch();return true;}
};
extern Gfx tft,display;
extern bool sdCardOK,oledOK;extern uint8_t oledAddress;
inline bool displaysReady(){return powered;}
inline bool presentOLED(bool=false){assert(powered);++oledWrites;return oledAck;}
inline bool mountSD(bool create=true){assert(!create);sdCardOK=true;return true;}
struct SDMock {int cardType(){return 1;}uint64_t cardSize(){return 10000000;}bool readRAW(uint8_t*,uint32_t){return true;}};extern SDMock SD;
struct KeypadMock {void setInputContext(BPCInput::Context){}bool isSwitchPressed(uint8_t sw){return bool(heldMask&(1u<<sw));}const char* inputModeName(){return "DEFAULT";}bool ready(){return true;}uint8_t address(){return 0x34;}};extern KeypadMock Keypad;
namespace Transfer {inline bool active(){return transferActive;}}
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_SPIRAM 4
inline uint32_t heap_caps_get_free_size(int){return 290000;}inline uint32_t heap_caps_get_largest_free_block(int){return 220000;}
inline bool heap_caps_check_integrity_all(bool){return true;}inline void* heap_caps_malloc(size_t n,int){if(failMemory)return nullptr;void* p=malloc(n);allocations.push_back(p);return p;}
inline void heap_caps_free(void* p){auto i=std::find(allocations.begin(),allocations.end(),p);assert(i!=allocations.end());allocations.erase(i);free(p);}
#define CHIP_FEATURE_WIFI_BGN 1
#define CHIP_FEATURE_BLE 2
#define CHIP_FEATURE_BT 4
struct esp_chip_info_t{uint32_t revision,cores,features;};inline void esp_chip_info(esp_chip_info_t* p){*p={2,2,3};}
inline int esp_reset_reason(){return 1;}
using esp_err_t=int;
#define ESP_OK 0
inline const char* esp_err_to_name(int e){return e?"MOCK_ERROR":"ESP_OK";}
struct esp_partition_t{uint32_t address,size;};inline const esp_partition_t* esp_ota_get_running_partition(){static esp_partition_t p{0x10000,0x400000};return &p;}
struct esp_partition_pos_t{uint32_t address,size;};struct esp_image_metadata_t{};
#define ESP_IMAGE_VERIFY_SILENT 0
inline int esp_image_verify(int,const esp_partition_pos_t*,esp_image_metadata_t*){return 0;}
#define WIFI_OFF 0
#define WIFI_STA 1
#define WIFI_SCAN_FAILED -2
struct WiFiMock {
 int getMode(){return wifiMode;}bool mode(int m){wifiMode=m;return true;}
 int scanNetworks(bool a,bool h,bool p,uint32_t t){assert(a&&h&&p&&t==120);wifiResults=-1;return -1;}
 int scanComplete(){return wifiResults;}void scanDelete(){}int channel(int){return 6;}int RSSI(int){return -50;}int encryptionType(int){return 3;}
};extern WiFiMock WiFi;
inline int esp_wifi_scan_stop(){return 0;}
#define ESP_BT_CONTROLLER_STATUS_IDLE 0
#define ESP_BT_CONTROLLER_STATUS_ENABLED 2
#define ESP_BLUEDROID_STATUS_ENABLED 2
#define ESP_BT_MODE_BLE 1
#define BT_CONTROLLER_INIT_CONFIG_DEFAULT() {}
struct esp_bt_controller_config_t{};
inline int esp_bt_controller_get_status(){return btStatus;}
inline int esp_bt_controller_init(esp_bt_controller_config_t*){++btInitCount;if(bleInitError)return bleInitError;btStatus=1;return 0;}
inline int esp_bt_controller_enable(int){btStatus=2;return 0;}inline int esp_bt_controller_disable(){btStatus=1;return 0;}
inline int esp_bt_controller_deinit(){++btDeinitCount;btStatus=0;return 0;}
inline int esp_bluedroid_get_status(){return blueStatus;}inline int esp_bluedroid_init(){blueStatus=1;return 0;}
inline int esp_bluedroid_enable(){blueStatus=2;return 0;}inline int esp_bluedroid_disable(){blueStatus=1;return 0;}inline int esp_bluedroid_deinit(){blueStatus=0;return 0;}
using esp_gap_ble_cb_event_t=int;
#define ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT 1
#define ESP_GAP_BLE_SCAN_RESULT_EVT 2
#define ESP_GAP_BLE_SCAN_START_COMPLETE_EVT 3
#define ESP_BT_STATUS_SUCCESS 0
#define ESP_GAP_SEARCH_INQ_RES_EVT 1
#define ESP_GAP_SEARCH_INQ_CMPL_EVT 2
struct esp_ble_gap_cb_param_t {struct {int status;}scan_param_cmpl,scan_start_cmpl;struct{int search_evt;}scan_rst;};
extern void(*bleCallback)(esp_gap_ble_cb_event_t,esp_ble_gap_cb_param_t*);
inline int esp_ble_gap_register_callback(void(*p)(esp_gap_ble_cb_event_t,esp_ble_gap_cb_param_t*)){bleCallback=p;return 0;}
struct esp_ble_scan_params_t {int scan_type,own_addr_type,scan_filter_policy,scan_interval,scan_window,scan_duplicate;};
#define BLE_SCAN_TYPE_PASSIVE 1
#define BLE_ADDR_TYPE_PUBLIC 0
#define BLE_SCAN_FILTER_ALLOW_ALL 0
#define BLE_SCAN_DUPLICATE_ENABLE 1
inline int esp_ble_gap_set_scan_params(esp_ble_scan_params_t* p){assert(p->scan_type==BLE_SCAN_TYPE_PASSIVE);esp_ble_gap_cb_param_t q={};bleCallback(1,&q);return 0;}
inline int esp_ble_gap_start_scanning(int n){assert(n==3);return 0;}inline int esp_ble_gap_stop_scanning(){return 0;}
using i2s_mode_t=int;
#define I2S_MODE_MASTER 1
#define I2S_MODE_TX 2
#define I2S_BITS_PER_SAMPLE_16BIT 16
#define I2S_CHANNEL_FMT_RIGHT_LEFT 1
#define I2S_COMM_FORMAT_STAND_I2S 1
#define I2S_PIN_NO_CHANGE -1
#define I2S_NUM_0 0
struct i2s_config_t{int mode,sample_rate,bits_per_sample,channel_format,communication_format,intr_alloc_flags,dma_buf_count,dma_buf_len;bool tx_desc_auto_clear;};
struct i2s_pin_config_t{int bck_io_num,ws_io_num,data_out_num,data_in_num,mck_io_num;};
inline int i2s_driver_install(int,i2s_config_t* p,int,void*){assert(p->sample_rate==16000);++driverInstalls;return i2sFail?1:0;}
inline int i2s_set_pin(int,i2s_pin_config_t* p){assert(p->bck_io_num==1&&p->ws_io_num==2&&p->data_out_num==14&&p->data_in_num==-1);return 0;}
inline int i2s_zero_dma_buffer(int){return 0;}
inline int i2s_stop(int){return 0;}inline int i2s_driver_uninstall(int){++driverUninstalls;return 0;}
inline int i2s_write(int,const void* data,size_t n,size_t* written,int timeout){assert(timeout==0);const int16_t* p=(const int16_t*)data;for(unsigned i=0;i<n/2;++i)assert(abs(p[i])<=256);*written=n;return 0;}
inline uint8_t lastR=0,lastG=0,lastB=0;
inline void neopixelWrite(uint8_t pin,uint8_t r,uint8_t g,uint8_t b){assert(pin==21&&r<=48&&g<=48&&b<=48);lastR=r;lastG=g;lastB=b;++ledWrites;}
