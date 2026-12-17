#include <Arduino.h>
#include "diagnostics_config.h"
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
#include "s3_diagnostics.h"
#include "diagnostic_signals.h"
#include "s3_board.h"
#include "hardware.h"
#include "hardware_config.h"
#include "keypad.h"
#include "transfer.h"
#include "target_config.h"
#include "usb_mouse_test.h"
#include "usb_storage_test.h"
#include "diagnostic_rainbow.h"
#include <Wire.h>
#include <WiFi.h>
#include <esp_chip_info.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
#include <esp_wifi.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <driver/i2s.h>
#include "status_led.h"
#include <math.h>
#include <stdarg.h>
#include <ctype.h>

namespace BoardDiagnostics {
namespace {
                                                                              
bool writeDiagnosticLED(uint8_t r,uint8_t g,uint8_t b) { return StatusLED::testColor(r,g,b); }
constexpr unsigned MAX_LINES=34;
char lines[MAX_LINES][49] = {};
unsigned rows=0;
bool initialized=false, startupReport=false, watching=false, redraw=false;
uint32_t lastInputs=0, lastSummary=0, keysSeen=0, keysDown=0;
DiagnosticSignal hall, card, buttons[4];
S3Board::MCPState previousMCP;
bool hadMCP=false;
uint32_t lastKeypadStatus=0,lastKeypadPrint=0;
uint8_t keypadStatus[5]={};
bool haveKeypadStatus=false;

void keypadSnapshot(bool force=false) {
    const uint32_t now=millis();
    if(!force&&uint32_t(now-lastKeypadStatus)<500u)return;
    lastKeypadStatus=now;
    const uint8_t regs[]={0x01,0x02,0x03,0x14,0x15};
    uint8_t values[5]={};
    const uint8_t address=Keypad.address();
    if(!address){if(force)Serial.println("[TCA] No initialized keyboard address; matrix result UNKNOWN.");return;}
    for(unsigned i=0;i<5;++i) {
        const uint8_t e=S3Board::diagnosticRead(address,regs[i],&values[i],1);
        if(e){if(force||uint32_t(now-lastKeypadPrint)>=3000u){lastKeypadPrint=now;Serial.printf("[TCA] register 0x%02X read ERROR=%u; inputs UNKNOWN\r\n",regs[i],e);}return;}
    }
    if(force||!haveKeypadStatus||memcmp(values,keypadStatus,5)||uint32_t(now-lastKeypadPrint)>=3000u) {
        Serial.printf("[TCA] ready=%s INT=%s CFG=%02X INT_STAT=%02X FIFO=%u ROWS=%02X COLS=%02X seen=%u/23\r\n",
            Keypad.ready()?"YES":"NO",digitalRead(15)?"HIGH":"LOW",values[0],values[1],values[2]&15,values[3]&15,values[4]&0x3F,__builtin_popcount(keysSeen));
        lastKeypadPrint=now;
    }
    memcpy(keypadStatus,values,5);haveKeypadStatus=true;
}

enum class Test : uint8_t { None, Audio, Vibration, LED, Display, WiFi, BLE, Mouse, Storage };
Test test=Test::None;
uint32_t testStart=0, lastTestStep=0;
unsigned testStep=0;
bool audioInstalled=false;
uint32_t audioFrames=0;
volatile uint32_t bleCount=0;
volatile bool bleDone=false;
volatile int bleError=0;
bool btOwned=false, bluedroidOwned=false;

void add(const char* format, ...) {
    if (rows>=MAX_LINES) return;
    va_list args;va_start(args,format);vsnprintf(lines[rows++],49,format,args);va_end(args);
}
const char* logicLevel(bool value) { return value ? "HIGH" : "LOW"; }
void summary() {
    rows=0;
    add("Shell %s / ESP32-S3",BPC_SHELL_VERSION);
    add("Flash %lu MiB / PSRAM %lu KiB",(unsigned long)(ESP.getFlashChipSize()/1048576),(unsigned long)(ESP.getPsramSize()/1024));
    add("Internal RAM free: %u KiB",unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)/1024));
    S3Board::MCPState m;const bool ok=S3Board::inspectMCP(m);
    add("MCP23S17: %s",ok?"register read OK":"not responding");
    add("Hall GPIO16: %s / edges %lu",logicLevel(digitalRead(16)),(unsigned long)hall.transitions);
    add("Hall response: %s",hall.sawHigh&&hall.sawLow?"both levels observed":"move magnet to test");
    add("SD filesystem: %s",sdCardOK?"mounted":"not mounted");
    if(ok) add("SD detect GPA0: %s",logicLevel(m.pinsA&1));else add("SD detect: MCP unavailable");
    add("TCA8418: %s / seen %u of 23 keys",Keypad.ready()?"ready":"missing",__builtin_popcount(keysSeen));
    add("TCA INT GPIO15: %s",logicLevel(digitalRead(15)));
    if(ok) {
        add("Encoder: +%lu / -%lu steps",(unsigned long)m.encoderPlus,(unsigned long)m.encoderMinus);
        add("FPC buttons GPB0..3: %u%u%u%u",bool(m.pinsB&1),bool(m.pinsB&2),bool(m.pinsB&4),bool(m.pinsB&8));
        add("Header GPA1..3: %u%u%u",bool(m.pinsA&2),bool(m.pinsA&4),bool(m.pinsA&8));
        add("Host/amp/vibration latch: %u/%u/%u",bool(m.latchA&0x10),bool(m.latchB&0x10),bool(m.latchB&0x20));
    }
    const auto& p=S3Board::power();
    if(p.state==S3Board::BatteryState::Valid) add("BAT+ %u mV / estimated %u%%",p.millivolts,p.percent);
    else add("%s",S3Board::batteryStateText());
    add("%s",S3Board::chargeStateText());
    add("Battery presence: no separate detect pin");
    add("OLED: %s / 0x%02X",oledOK?"initialized":"not initialized",oledAddress);
    add("TFT: configured ST7789 / 320x240");
    add("TFT/OLED picture: visual test required");
    add("Audio MAX98357: no digital reply pin");
    add("LED / motor: no feedback pins");
    add("Power rails / mux: meter test required");
    add("WiFi/BLE RF: use diag wifi / diag ble");
    add("%s",USBStorageTest::active()?USBStorageTest::status():USBMouseTest::status());
    add("Full report: PuTTY command diag");
}
void registers(uint8_t address,const uint8_t* regs,size_t count,size_t width) {
    for(size_t i=0;i<count;++i) {
        uint8_t data[2]={};const uint8_t error=S3Board::diagnosticRead(address,regs[i],data,width);
        Serial.printf("  addr=0x%02X reg=0x%02X: ",address,regs[i]);
        if(error){Serial.printf("READ ERROR %u (2=NACK, 254=short read)\r\n",error);break;}
        if(width==2)Serial.printf("0x%02X%02X\r\n",data[0],data[1]);else Serial.printf("0x%02X\r\n",data[0]);
    }
}
void inputs(bool force) {
    const uint32_t now=millis();
    if(!force&&uint32_t(now-lastInputs)<10)return;
    lastInputs=now;
    const bool changed=hall.sample(digitalRead(16)!=LOW,now);
    if(watching&&(changed||force))Serial.printf("[HALL U21] GPIO16=%s; edges=%lu; both levels=%s; display gate follows this net\r\n",logicLevel(hall.stable),(unsigned long)hall.transitions,hall.sawLow&&hall.sawHigh?"YES":"NO");
    S3Board::MCPState m;
    if(!S3Board::inspectMCP(m)) {
        if(watching&&hadMCP)Serial.println("[MCP] Communication lost; external inputs now UNKNOWN");
        hadMCP=false;return;
    }
    const bool cdChanged=card.sample(m.pinsA&1,now);
    if(watching&&(cdChanged||force))Serial.printf("[SD CONTACT] GPA0=%s; edges=%lu; contact level is not a filesystem test\r\n",logicLevel(card.stable),(unsigned long)card.transitions);
    for(unsigned i=0;i<4;++i) {
        const bool edge=buttons[i].sample(m.pinsB&(1<<i),now);
        if(watching&&(edge||force))Serial.printf("[FPC BUTTON_%u] GPB%u=%s; edges=%lu\r\n",i+1,i,logicLevel(buttons[i].stable),(unsigned long)buttons[i].transitions);
    }
    if(watching&&(force||!hadMCP||m.encoderPlus!=previousMCP.encoderPlus||m.encoderMinus!=previousMCP.encoderMinus))
        Serial.printf("[ENCODER] A=%u B=%u; complete steps +%lu / -%lu\r\n",bool(m.pinsB&0x40),bool(m.pinsB&0x80),(unsigned long)m.encoderPlus,(unsigned long)m.encoderMinus);
    hadMCP=true;previousMCP=m;
}
void stopTest() {
    if(test==Test::Mouse){USBMouseTest::stop();if(USBMouseTest::active())return;}
    if(test==Test::Storage){USBStorageTest::stop();if(USBStorageTest::active())return;}
    if(test==Test::Audio){if(!S3Board::diagnosticAmp(false))Serial.println("Audio OFF command sent; readback not confirmed.");if(audioInstalled){i2s_stop(I2S_NUM_0);i2s_driver_uninstall(I2S_NUM_0);audioInstalled=false;}}
    if(test==Test::Vibration&&!S3Board::diagnosticVibration(false))Serial.println("Vibration OFF command sent; readback not confirmed.");
    if(test==Test::LED)StatusLED::endTest();
    if(test==Test::Display)redraw=true;
    if(test==Test::WiFi){esp_wifi_scan_stop();WiFi.scanDelete();WiFi.mode(WIFI_OFF);}
    if(test==Test::BLE){
        if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_ENABLED)esp_ble_gap_stop_scanning();
        if(bluedroidOwned){if(esp_bluedroid_get_status()==ESP_BLUEDROID_STATUS_ENABLED)esp_bluedroid_disable();esp_bluedroid_deinit();bluedroidOwned=false;}
        if(btOwned){if(esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_ENABLED)esp_bt_controller_disable();esp_bt_controller_deinit();btOwned=false;}
    }
    test=Test::None;
}
void bleEvent(esp_gap_ble_cb_event_t event,esp_ble_gap_cb_param_t* param) {
    if(event==ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT){
        if(param->scan_param_cmpl.status!=ESP_BT_STATUS_SUCCESS){bleError=param->scan_param_cmpl.status;bleDone=true;}
        else {const esp_err_t e=esp_ble_gap_start_scanning(3);if(e!=ESP_OK){bleError=e;bleDone=true;}}
    }
    if(event==ESP_GAP_BLE_SCAN_START_COMPLETE_EVT&&param->scan_start_cmpl.status!=ESP_BT_STATUS_SUCCESS){bleError=param->scan_start_cmpl.status;bleDone=true;}
    if(event==ESP_GAP_BLE_SCAN_RESULT_EVT){
        if(param->scan_rst.search_evt==ESP_GAP_SEARCH_INQ_RES_EVT)++bleCount;
        if(param->scan_rst.search_evt==ESP_GAP_SEARCH_INQ_CMPL_EVT)bleDone=true;
    }
}
bool startTest(Test wanted) {
    if(test!=Test::None){Serial.println("BUSY: diag stop cancels the current test.");return false;}
    if(Transfer::active()){Serial.println("BUSY: close Wi-Fi transfer before active diagnostics.");return false;}
    test=wanted;testStart=lastTestStep=millis();testStep=0;return true;
}
void startAudio() {
    if(!S3Board::ready()){Serial.println("Audio SKIP: MCP23S17 unavailable.");return;}
    S3Board::MCPState prior;
    if(!S3Board::inspectMCP(prior)||(prior.latchB&0x10)){Serial.println("Audio SKIP: amplifier already enabled or control readback unavailable.");return;}
    if(!startTest(Test::Audio))return;
    i2s_config_t config={};config.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    config.sample_rate=16000;config.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;config.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    config.intr_alloc_flags=0;config.dma_buf_count=4;config.dma_buf_len=128;config.tx_desc_auto_clear=true;
    esp_err_t e=i2s_driver_install(I2S_NUM_0,&config,0,nullptr);
    if(e==ESP_OK){
        audioInstalled=true;i2s_pin_config_t pins={};pins.bck_io_num=1;pins.ws_io_num=2;pins.data_out_num=14;pins.data_in_num=I2S_PIN_NO_CHANGE;pins.mck_io_num=I2S_PIN_NO_CHANGE;
        e=i2s_set_pin(I2S_NUM_0,&pins);
    }
    if(e==ESP_OK)i2s_zero_dma_buffer(I2S_NUM_0);
    if(e!=ESP_OK||!S3Board::diagnosticAmp(true)){
        Serial.printf("Audio TEST FAILED to start, I2S error=%s; amp latch readback required\r\n",esp_err_to_name(e));stopTest();return;
    }
    audioFrames=0;
    Serial.println("Audio TEST: quiet 500 Hz / 1 second; BCLK=GPIO1 LRCLK=GPIO2 DIN=GPIO14; enable=GPB4.");
    Serial.println("MAX98357 has no ACK/status channel. Listen to speaker or measure OUTP/OUTN differentially.");
}
void startBLE() {
    if(esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_IDLE){Serial.println("BLE SKIP: controller already owned by another task.");return;}
    if(!startTest(Test::BLE))return;
    bleCount=0;bleDone=false;bleError=0;
    esp_bt_controller_config_t config=BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_err_t e=esp_bt_controller_init(&config);
    if(e==ESP_OK){btOwned=true;e=esp_bt_controller_enable(ESP_BT_MODE_BLE);}
    if(e==ESP_OK){e=esp_bluedroid_init();if(e==ESP_OK)bluedroidOwned=true;}
    if(e==ESP_OK)e=esp_bluedroid_enable();
    if(e==ESP_OK)e=esp_ble_gap_register_callback(bleEvent);
    if(e==ESP_OK){
        esp_ble_scan_params_t params={};params.scan_type=BLE_SCAN_TYPE_PASSIVE;params.own_addr_type=BLE_ADDR_TYPE_PUBLIC;
        params.scan_filter_policy=BLE_SCAN_FILTER_ALLOW_ALL;params.scan_interval=0x50;params.scan_window=0x30;params.scan_duplicate=BLE_SCAN_DUPLICATE_ENABLE;
        e=esp_ble_gap_set_scan_params(&params);
    }
    if(e!=ESP_OK){Serial.printf("BLE scan start ERROR: %s\r\n",esp_err_to_name(e));stopTest();return;}
    Serial.println("BLE TEST: passive advertisement reception for 3 seconds; no pairing or connections.");
}
void testPoll() {
    const uint32_t now=millis(),elapsed=now-testStart;
    switch(test){
    case Test::Audio: {
        if(elapsed>2500){Serial.println("Audio: transmit timeout; chip/speaker result UNKNOWN.");stopTest();break;}
        if(audioFrames>=16000){if(elapsed>=1150){Serial.println("Audio: I2S data queued; audible output NOT automatically verified; amp OFF.");stopTest();}break;}
        int16_t samples[128*2];const unsigned n=min(128u,16000u-audioFrames);
        for(unsigned i=0;i<n;++i){const uint32_t frame=audioFrames+i;const float fade=min(1.0f,min(frame/320.0f,(16000-frame)/320.0f));
            const int16_t v=int16_t(256.0f*fade*sinf(float(frame%32)*0.19634954f));samples[i*2]=samples[i*2+1]=v;}
        size_t written=0;const esp_err_t e=i2s_write(I2S_NUM_0,samples,n*4,&written,0);
        if(e!=ESP_OK){Serial.printf("Audio DMA error: %s\r\n",esp_err_to_name(e));stopTest();}else audioFrames+=written/4;
        break;
    }
    case Test::Vibration:
        if(elapsed>=150){stopTest();Serial.println("Vibration: 150 ms enable pulse complete, latch OFF; motor response requires observation.");}break;
    case Test::LED:
        if(elapsed>=30000){stopTest();Serial.println("WS2812: rainbow ended; automatic status lighting restored. Confirm actual light by eye.");}
        else if(uint32_t(now-lastTestStep)>=20){
            lastTestStep=now;const auto c=DiagnosticRainbow::color(elapsed);
            if(!writeDiagnosticLED(c.r,c.g,c.b))stopTest();
        }break;
    case Test::Display:
        if(!displaysReady()||elapsed>=2500){stopTest();Serial.println("Visual test ended; panel response requires observation.");}break;
    case Test::WiFi: {
        const int count=WiFi.scanComplete();
        if(count>=0){Serial.printf("WiFi receive test: %d networks found. Zero is not proof of a hardware fault.\r\n",count);
            for(int i=0;i<min(count,12);++i)Serial.printf("  ch=%d RSSI=%d dBm auth=%u\r\n",WiFi.channel(i),WiFi.RSSI(i),unsigned(WiFi.encryptionType(i)));
            stopTest();}
        else if(count==WIFI_SCAN_FAILED||elapsed>6500){Serial.println("WiFi scan ERROR or timeout.");stopTest();}break;
    }
    case Test::BLE:
        if(bleDone||elapsed>6000){Serial.printf("BLE receive test: advertisements=%lu; status=%d; %s\r\n",(unsigned long)bleCount,bleError,bleDone?"finished":"timeout");
            Serial.println("Zero advertisements is not proof of a hardware fault. Bluetooth Classic is not supported by ESP32-S3.");stopTest();}break;
    case Test::Mouse:
        USBMouseTest::poll();if(!USBMouseTest::active())test=Test::None;break;
    case Test::Storage:
        USBStorageTest::poll();if(!USBStorageTest::active())test=Test::None;break;
    default: break;
    }
}
void scanBus() {
    Serial.printf("System I2C SDA8=%s SCL9=%s, 100 kHz\r\n",logicLevel(digitalRead(8)),logicLevel(digitalRead(9)));
    if(!digitalRead(8)||!digitalRead(9)){Serial.println("SCAN SKIP: bus line LOW; check wiring/pullups/power. No GPIO drive or bus reset attempted.");return;}
    unsigned count=0;
    for(uint8_t addr=8;addr<0x78;++addr){Wire.beginTransmission(addr);const uint8_t e=Wire.endTransmission(true);
        if(!e){++count;Serial.printf("  ACK at 0x%02X%s\r\n",addr,addr==0x34?" TCA8418 expected":addr==0x36?" MAX17048 expected":addr==0x75?" IP5306 expected":" unknown device");}
        else if(e!=2){Serial.printf("  SCAN STOP: address0x%02X bus error=%u\r\n",addr,e);return;}
    }
    Serial.printf("System I2C ACK count=%u; ACK does not identify or certify a chip. OLED is on a different bus.\r\n",count);
}
void memoryTest() {
    Serial.printf("Heap allocator integrity: %s\r\n",heap_caps_check_integrity_all(false)?"PASS":"FAIL");
    for(unsigned part=0;part<2;++part){const size_t n=part?65536:8192;const uint32_t caps=MALLOC_CAP_8BIT|(part?MALLOC_CAP_SPIRAM:MALLOC_CAP_INTERNAL);
        auto* block=static_cast<uint8_t*>(heap_caps_malloc(n,caps));
        if(!block){Serial.printf("%s sample: SKIP, allocation failed\r\n",part?"PSRAM":"Internal RAM");continue;}
        volatile uint8_t* p=block;bool ok=true;size_t failed=0;
        for(unsigned pass=0;pass<4&&ok;++pass){for(size_t i=0;i<n;++i)p[i]=uint8_t((i^(i>>8))+pass*0x55);
            for(size_t i=0;i<n;++i)if(p[i]!=uint8_t((i^(i>>8))+pass*0x55)){ok=false;failed=i;break;}yield();}
        heap_caps_free(block);Serial.printf("%s %u-byte sample: %s; failed offset=%u. Allocated sample only, not all RAM.\r\n",part?"PSRAM":"Internal RAM",unsigned(n),ok?"PASS":"FAIL",unsigned(failed));
    }
    const esp_partition_t* running=esp_ota_get_running_partition();
    if(running){esp_partition_pos_t position={running->address,running->size};esp_image_metadata_t meta={};
        const esp_err_t e=esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&position,&meta);
        Serial.printf("Running flash image checksum/SHA: %s; app address0x%08lX. Read-only test.\r\n",esp_err_to_name(e),(unsigned long)running->address);}
}
}             

void begin(){if(initialized)return;initialized=true;pinMode(15,INPUT);inputs(true);summary();}
void report(){
    if(test!=Test::None){Serial.println("BUSY: report deferred until active test ends; use diag stop to cancel.");return;}
    if(!initialized)begin();
    inputs(true);summary();
    Serial.println("\r\n===== STERN OS / V2 NETLIST HARDWARE DIAGNOSTICS =====");
    Serial.println("Source: Netlist_Schematic1_1_2026-11-18.tel; U9 MODULE PADS are translated to ESP32 GPIOs.");
    Serial.println("OK=specified read/test passed. UNKNOWN/NOT TESTED is not a hardware failure.");
    esp_chip_info_t chip={};esp_chip_info(&chip);
    Serial.printf("[MCU U9] %s rev=%u cores=%u CPU=%u MHz reset_reason=%d; UART0 TX43/RX44 through CH340\r\n",ESP.getChipModel(),chip.revision,chip.cores,ESP.getCpuFreqMHz(),int(esp_reset_reason()));
    Serial.printf("[MEMORY] Flash=%lu bytes expected33554432; PSRAM heap=%lu free=%lu; internal heap=%u largest=%u\r\n",(unsigned long)ESP.getFlashChipSize(),(unsigned long)ESP.getPsramSize(),(unsigned long)ESP.getFreePsram(),unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
    Serial.println("Memory contents not tested by sizes alone: diag mem performs allocated RAM samples and flash image verification.");
    Serial.printf("[SYSTEM I2C] SDA GPIO8=%s SCL GPIO9=%s, 100 kHz; diag scan checks all normal addresses\r\n",logicLevel(digitalRead(8)),logicLevel(digitalRead(9)));
    S3Board::MCPState m;const bool mcp=S3Board::inspectMCP(m);
    Serial.printf("[MCP23S17 U10] SPI MOSI11/MISO13/SCK12/CS4, address0: %s\r\n",mcp?"IOCON read OK":"NO VALID RESPONSE");
    if(mcp){
        Serial.printf("  IOCON=%02X IODIRA=%02X IODIRB=%02X OLATA=%02X OLATB=%02X GPIOA=%02X GPIOB=%02X\r\n",m.iocon,m.directionA,m.directionB,m.latchA,m.latchB,m.pinsA,m.pinsB);
        Serial.printf("  Directions expected CF/CF: %s; values are register/pin readback, not voltage/current measurements.\r\n",m.directionA==0xCF&&m.directionB==0xCF?"MATCH":"MISMATCH");
        Serial.printf("  GPA4 host EN latch=%u; GPA5 TFT RESET=%u; GPB4 amp EN=%u; GPB5 vibration EN=%u\r\n",bool(m.latchA&0x10),bool(m.latchA&0x20),bool(m.latchB&0x10),bool(m.latchB&0x20));
        Serial.printf("[SD CONTACT U17.CD] U10.GPA0=%s; edges=%lu; mount result is independent\r\n",logicLevel(m.pinsA&1),(unsigned long)card.transitions);
        Serial.printf("[ENCODER SW24] GPB6(A)=%u GPB7(B)=%u; full steps +%lu / -%lu; turn both ways to test\r\n",bool(m.pinsB&0x40),bool(m.pinsB&0x80),(unsigned long)m.encoderPlus,(unsigned long)m.encoderMinus);
        Serial.printf("[FPC U3] BUTTON1..4 on GPB0..3: %u/%u/%u/%u; press each to test\r\n",bool(m.pinsB&1),bool(m.pinsB&2),bool(m.pinsB&4),bool(m.pinsB&8));
        Serial.printf("[HEADER U20] pin1=GPA3:%u pin2=GPA2:%u pin3=GPA1:%u; inputs only\r\n",bool(m.pinsA&8),bool(m.pinsA&4),bool(m.pinsA&2));
    }
    Serial.printf("[HALL U21] U21.3 -> U9.pad9=GPIO16 -> U1.EN: %s; edges=%lu; both levels seen=%s\r\n",logicLevel(digitalRead(16)),(unsigned long)hall.transitions,hall.sawLow&&hall.sawHigh?"YES":"NO");
    Serial.println("  GPIO16 remains INPUT. Stable HIGH/LOW alone cannot distinguish magnet position, missing chip, or stuck signal.");
    Serial.printf("[POWER COMMANDS] U5.EN GPIO5=%s; U14.EN GPIO6=%s; KEY transistor GPIO17=%s (LOW=released)\r\n",logicLevel(digitalRead(5)),logicLevel(digitalRead(6)),logicLevel(digitalRead(17)));
    Serial.println("  Commands do not prove actual 3V3/5V. No auto power cycling, KEY pulses or charger configuration writes in diagnostics.");
    Serial.println("[IP5306 U6 @0x75] Read-only control/settings/status:");
    const uint8_t ip[]={0,1,2,0x20,0x21,0x22,0x23,0x24,0x70,0x71,0x72};registers(0x75,ip,sizeof(ip),1);
    Serial.println("[MAX17048 U18 @0x36] VCELL/SOC/MODE/VERSION/CONFIG/STATUS:");
    const uint8_t gauge[]={2,4,6,8,0x0C,0x1A};registers(0x36,gauge,sizeof(gauge),2);
    const auto& p=S3Board::power();
    Serial.printf("  Cached sample revision=%lu: %s, %u mV; %s\r\n",(unsigned long)p.revision,S3Board::batteryStateText(),p.millivolts,S3Board::chargeStateText());
    if(p.state==S3Board::BatteryState::Valid)Serial.printf("  Estimated SOC=%u%%. BAT+ may be powered by charger without a cell. Physical battery presence UNKNOWN.\r\n",p.percent);
    const auto& charge=BatteryService::control();const auto& counts=BatteryService::statistics();
    Serial.printf("[CHARGE POLICY] ceiling=%u%% (0=FULL) request=%s confirmed=%s reconnect=%s cable=%s storage=%s\r\n",unsigned(charge.limitPercent),charge.held?"OFF":"ON",charge.confirmed?"YES":"NO",charge.reconnect?"required":"no",!charge.cableKnown?"unknown":charge.cable?"attached":"detached",charge.storageOK?"OK":"ERROR");
    Serial.printf("[CHARGE PROFILE] target1C=1500mA; BAT CC; current-code14/map1450mA; confirmed=%s error=%u reg23=%02X reg24=%02X; CELL CURRENT NOT MEASURED\r\n",charge.profileConfirmed?"YES":"NO",charge.profileError,charge.loopRegister,charge.currentRegister);
    Serial.printf("[CHARGE STATS] sessions=%lu USB connections=%lu ceiling stops=%lu; observed since feature install, NOT full wear cycles\r\n",(unsigned long)counts.charges,(unsigned long)counts.connections,(unsigned long)counts.limitStops);
    Serial.println("  Battery health and actual full capacity: NOT MEASURED. Remaining mAh estimates use nominal1500mAh label.");
    Serial.printf("[TCA8418 U16] init=%s addr=0x%02X; INT U9.pad8=GPIO15:%s; matrix4x6, 23 switches, SW11 absent\r\n",Keypad.ready()?"OK":"missing",Keypad.address(),logicLevel(digitalRead(15)));
    const uint8_t kb[]={1,2,3,0x1D,0x1E,0x1F,0x23,0x24,0x25};registers(Keypad.ready()?Keypad.address():0x34,kb,sizeof(kb),1);
    Serial.printf("  Unique keys observed=%u/23; event FIFO is NOT read or flushed by this report.\r\n",__builtin_popcount(keysSeen));
    Serial.printf("[OLED] MCP GPA7=SDA/GPA6=SCL; display rail=%s; init=%s addr=0x%02X\r\n",S3Board::displaySupplyEnabled()?"enabled":"disabled",oledOK?"OK":"missing",oledAddress);
    if(mcp&&S3Board::displaySupplyEnabled())Serial.printf("  Address ACK: 0x3C=%s 0x3D=%s; ACK is not a visual test\r\n",S3Board::oledProbe(0x3C)?"YES":"NO",S3Board::oledProbe(0x3D)?"YES":"NO");
    else Serial.println("  Probe SKIP: display rail or MCP unavailable.");
    Serial.printf("[TFT] configured ST7789 320x240, MOSI40/SCLK39/CS38/DC18/reset GPA5; initialized=%s\r\n",displaysReady()?"YES":"NO");
    Serial.println("  No dedicated TFT readback line in netlist. SD MISO41 must not be mistaken for TFT chip feedback. diag display is visual.");
    Serial.printf("[SD U17] mounted=%s; SCK39/MOSI40/MISO41/CS42 at4MHz\r\n",sdCardOK?"YES":"NO");
    if(sdCardOK)Serial.printf("  type=%u size=%llu bytes; sector0 read requires diag sd\r\n",unsigned(SD.cardType()),(unsigned long long)SD.cardSize());
    Serial.println("[MAX98357 U13] I2S DIN14/LRCLK2/BCLK1; shutdown GPB4. No ACK/chip-ID/status return. diag audio tests transmission.");
    Serial.println("[VIBRATION Q6] enable GPB5. No motor feedback. diag vibrate sends one 150 ms pulse; diag stop cancels.");
    Serial.println("[WS2812 HEADER] GPIO21 -> R51 -> TP11. No LED feedback. diag led sends low-brightness RGB.");
    const uint32_t cc1=analogReadMilliVolts(7),cc2=analogReadMilliVolts(10);
    Serial.printf("[USB-C J1 CC] CC1 sense GPIO7~%lu mV; CC2 sense GPIO10~%lu mV (ADC estimates, NOT VBUS measurement)\r\n",(unsigned long)cc1,(unsigned long)cc2);
    Serial.println("[USB-C J2] D-/D+ GPIO19/20; native USB not initialized in this UART build. Enumeration NOT TESTED.");
    Serial.println("[USB HOST U19] EN=GPA4; no VBUS-voltage/FAULT feedback. Default OFF; diag mouse enables J2 for a mouse, never for connection to a PC.");
    Serial.println("[REGULATORS/MUX] U8/TPS63802 U12/TPS73733 U22/TPS2116 and load switches: no digital telemetry; measure rails with meter.");
    Serial.println("[BOOT/RESET] BOOT GPIO0 current level follows; reset EN is not a readable GPIO. RST operation observed by reboot only.");
    Serial.printf("  BOOT GPIO0=%s. CH340 TX observed in PuTTY; RX confirmed when a command is received.\r\n",logicLevel(digitalRead(0)));
    Serial.printf("[RADIO U9] WiFi capability=%s BLE=%s ClassicBT=%s. Capability is not an RF test.\r\n",chip.features&CHIP_FEATURE_WIFI_BGN?"YES":"NO",chip.features&CHIP_FEATURE_BLE?"YES":"NO",chip.features&CHIP_FEATURE_BT?"YES":"NO");
    Serial.printf("[INPUT REV05] mode=%s; FN alone cycles DEFAULT / LETTERS / 123; Ctrl+SW20 enters Y\r\n",Keypad.inputModeName());
    Serial.println("Commands: diag | diag watch / diag keys | diag stop | diag scan | diag mem | diag sd");
    Serial.println("Active tests: diag audio | diag led (30s rainbow) | diag vibrate (150ms) | diag display | diag wifi | diag ble");
    Serial.println("USB flash drive: diag usb (read-only capacity + sector0, LUN0); diag sd is the microSD slot test.");
    Serial.println("USB mouse: J1/CH340 -> PC/PuTTY, J2 -> adapter -> mouse; diag mouse starts, diag stop powers OFF. NO PC ON J2 IN HOST MODE.");
    Serial.println("===== END DIAGNOSTICS / NO SD LOG FILES WRITTEN =====\r\n");
}
bool command(const char* rawValue){
                                                                               
    char cleaned[96];unsigned length=0;bool gap=false;
    for(unsigned i=0;rawValue[i];++i) {
        const unsigned char c=rawValue[i];
        if(isspace(c)){gap=length!=0;continue;}
        if(length+(gap?1:0)+1>=sizeof(cleaned))return false;
        if(gap){cleaned[length++]=' ';gap=false;}
        cleaned[length++]=char(tolower(c));
    }
    cleaned[length]=0;
    const char* value=cleaned;
    if(strcmp(value,"diag")&&strncmp(value,"diag ",5))return false;
    Serial.printf("\r\n[UART RX OK] %s\r\n",value);
    if(!strcmp(value,"diag help")){
        Serial.println("diag: report | diag keys / diag watch: isolated inputs | diag scan: I2C | diag mem: memory | diag sd: microSD");
        Serial.println("diag vibrate: 150ms pulse | diag led: 30s rainbow | diag audio: tone | diag display: picture");
        Serial.println("diag usb: read-only USB flash | diag mouse: USB mouse | diag wifi | diag ble | diag stop");
    }
    else if(!strcmp(value,"diag"))report();
    else if(!strcmp(value,"diag watch")||!strcmp(value,"diag keys")){
        watching=true;inputs(true);keypadSnapshot(true);
        Serial.println("INPUT CAPTURE ON: press/release every matrix key, turn encoder, press FPC buttons. Menu/app actions suppressed; PuTTY: diag stop to exit.");
        Serial.println("[KEY SW...] means a real TCA matrix event. [ENCODER] means rotation; it is never counted as a matrix key.");
    }
    else if(!strcmp(value,"diag stop")){watching=false;stopTest();Serial.println("Watch/tests stopped; diagnostic outputs released.");}
    else if(test!=Test::None)Serial.println("BUSY: diag stop first.");
    else if(!strcmp(value,"diag scan"))scanBus();
    else if(!strcmp(value,"diag mem")){if(Transfer::active())Serial.println("SKIP during transfer.");else memoryTest();}
    else if(!strcmp(value,"diag sd")){
        if(Transfer::active())Serial.println("SKIP: close transfer first.");
        else if(!displaysReady())Serial.println("SD remount SKIP: shared TFT/SD bus not initialized or display supply off.");
        else if(!mountSD(false))Serial.println("SD mount FAILED: card may be absent; also check contacts, supply, format and SPI.");
        else {uint8_t sector[512];Serial.printf("SD sector0 read-only test: %s; capacity=%llu bytes. No files created or overwritten.\r\n",SD.readRAW(sector,0)?"PASS":"FAIL",(unsigned long long)SD.cardSize());}
    }
    else if(!strcmp(value,"diag audio"))startAudio();
    else if(!strcmp(value,"diag vibrate")){
        if(!S3Board::ready())Serial.println("Vibration SKIP: MCP unavailable.");
        else {
            S3Board::MCPState prior;
            if(!S3Board::inspectMCP(prior)||(prior.latchB&0x20))Serial.println("Vibration SKIP: output already enabled or control readback unavailable.");
            else if(startTest(Test::Vibration)){if(!S3Board::diagnosticVibration(true)){Serial.println("Vibration enable readback FAILED.");stopTest();}else Serial.println("Vibration test started: one 150 ms pulse; diag stop cancels.");}
        }
    }
    else if(!strcmp(value,"diag led")){
        if(startTest(Test::LED)){
            const auto c=DiagnosticRainbow::color(0);
            if(!writeDiagnosticLED(c.r,c.g,c.b))stopTest();
            else Serial.println("WS2812 GPIO21: TWO LEDs, smooth rainbow, brightness 48/255, 30 seconds. diag stop restores automatic status; confirm light by eye.");
        }
    }
    else if(!strcmp(value,"diag display")){
        if(!displaysReady())Serial.println("Display SKIP: unpowered or not initialized.");
        else if(startTest(Test::Display)){
            tft.fillRect(0,0,160,120,TFT_RED);tft.fillRect(160,0,160,120,TFT_GREEN);tft.fillRect(0,120,160,120,TFT_BLUE);tft.fillRect(160,120,160,120,TFT_WHITE);
            tft.setTextFont(1);tft.setTextSize(1);tft.setTextColor(TFT_BLACK,TFT_WHITE);tft.setCursor(170,170);tft.print("VISUAL TEST");
            if(oledOK){display.clearDisplay();display.drawRect(0,0,128,32,SSD1306_WHITE);display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(8,8);display.print("OLED VISUAL TEST");display.drawFastHLine(1,24,126,SSD1306_WHITE);presentOLED(true);}
            Serial.println("TFT RGB/white + OLED border/text for2.5s; check colors/pixels by eye.");
        }
    }
    else if(!strcmp(value,"diag wifi")){
        if(WiFi.getMode()!=WIFI_OFF)Serial.println("WiFi scan SKIP: radio is already in use.");
        else if(startTest(Test::WiFi)){
            if(!WiFi.mode(WIFI_STA)||WiFi.scanNetworks(true,true,true,120)==WIFI_SCAN_FAILED){Serial.println("WiFi scan failed to start.");stopTest();}
            else Serial.println("WiFi TEST: passive scan; no association, credentials or traffic sent to networks.");
        }
    }
    else if(!strcmp(value,"diag ble"))startBLE();
    else if(!strcmp(value,"diag usb")){
        if(startTest(Test::Storage)&&!USBStorageTest::start()&&!USBStorageTest::active())test=Test::None;
    }
    else if(!strcmp(value,"diag mouse")){
        if(startTest(Test::Mouse)&&!USBMouseTest::start()&&!USBMouseTest::active())test=Test::None;
    }
    else Serial.println("Unknown diagnostic command. Send ONE command per line; e.g. diag stop. Type diag help for the list.");
    return true;
}
void poll(){
    if(!initialized)return;
    inputs(false);testPoll();
    if(watching)keypadSnapshot();
    if(!startupReport&&test==Test::None&&millis()>1600&&S3Board::power().revision){startupReport=true;report();}
    if(uint32_t(millis()-lastSummary)>=1000){lastSummary=millis();summary();}
}
void keyEvent(uint8_t row,uint8_t column,bool down){
    if(row>=4||column>=6||(row==3&&column==2))return;
    const uint32_t mask=1u<<(row*6+column);const bool old=(keysDown&mask)!=0;if(old==down)return;
    if(down){keysDown|=mask;keysSeen|=mask;}else keysDown&=~mask;
    if(watching)Serial.printf("[KEY SW%u] row=%u col=%u %s; unique=%u/23\r\n",column*4+row,row,column,down?"DOWN":"UP",__builtin_popcount(keysSeen));
}
void matrixEvent(uint8_t raw,uint8_t row,uint8_t column){
    const uint8_t number=raw&0x7F;
    if(number<1||number>80||row>=4||column>=6||(row==3&&column==2)) {
        if(watching)Serial.printf("[TCA FIFO] raw=0x%02X ignored (outside populated matrix / GPI event)\r\n",raw);
        return;
    }
    keyEvent(row,column,(raw&0x80)!=0);
}
bool inputCapture(){return watching;}
bool visualActive(){return test==Test::Display;}
bool activeTest(){return test!=Test::None;}
bool takeRedraw(){const bool result=redraw;redraw=false;return result;}
unsigned lineCount(){return rows;}
const char* line(unsigned index){return index<rows?lines[index]:"";}
}
#endif
