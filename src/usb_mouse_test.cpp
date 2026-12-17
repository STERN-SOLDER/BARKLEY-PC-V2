#include <Arduino.h>
#include "diagnostics_config.h"
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
#include "usb_mouse_test.h"
#include "usb_storage_test.h"
#include "usb_mouse_config.h"
#include "hid_mouse_report.h"
#include "s3_board.h"
#include <usb/usb_host.h>
#include <esp_private/usb_phy.h>
#include <string.h>

#if ARDUINO_USB_CDC_ON_BOOT
#error "USB mouse test requires the CH340/UART0 console; J2 is the USB host."
#endif

namespace USBMouseTest {
namespace {
constexpr uint32_t SESSION_MS=120000, CONTROL_MS=2000;
constexpr unsigned REPORT_LIMIT=512;
enum class State { Off, Waiting, Opening, ReportDescriptor, ReportProtocol, BootProtocol, Reading, Unsupported, Closing };
State state=State::Off;
bool ownedHost=false,stopping=false,claimed=false,gone=false,closingDevice=false;
bool controlPending=false,controlDone=false,inputPending=false,inputDone=false;
bool cancelSent=false,freeAll=false,cleanupWarning=false,noDeviceWarning=false;
usb_host_client_handle_t client=nullptr;
usb_device_handle_t device=nullptr;
usb_transfer_t* control=nullptr;
usb_transfer_t* input=nullptr;
uint8_t address=0,pendingAddress=0;
USBMouseConfig::List interfaces;
unsigned interfaceIndex=0;
USBMouseConfig::Interface selected;
HIDMouse::Layout layout;
uint32_t startedAt=0,controlAt=0,cleanupAt=0,lastCheck=0,lastPrint=0,shortPackets=0,packets=0;
uint16_t buttons=0,pressed=0,released=0;
int64_t dx=0,dy=0,wheel=0,pan=0,positionX=0,positionY=0;
bool changed=false;

const char* transferStatus(usb_transfer_status_t value){
    switch(value){
    case USB_TRANSFER_STATUS_COMPLETED:return "COMPLETED";
    case USB_TRANSFER_STATUS_ERROR:return "BUS ERROR/CRC/NO RESPONSE";
    case USB_TRANSFER_STATUS_TIMED_OUT:return "TIMEOUT";
    case USB_TRANSFER_STATUS_CANCELED:return "CANCELED";
    case USB_TRANSFER_STATUS_STALL:return "STALL";
    case USB_TRANSFER_STATUS_OVERFLOW:return "OVERFLOW";
    case USB_TRANSFER_STATUS_NO_DEVICE:return "NO DEVICE";
    default:return "OTHER";
    }
}
void clientEvent(const usb_host_client_event_msg_t* message,void*){
    if(message->event==USB_HOST_CLIENT_EVENT_NEW_DEV){if(!stopping)pendingAddress=message->new_dev.address;}
    else if(message->event==USB_HOST_CLIENT_EVENT_DEV_GONE&&message->dev_gone.dev_hdl==device)gone=true;
}
void controlComplete(usb_transfer_t*){controlPending=false;controlDone=true;}
void inputComplete(usb_transfer_t*){inputPending=false;inputDone=true;}
void error(const char* operation,esp_err_t e){Serial.printf("[USB] %s: %s\r\n",operation,esp_err_to_name(e));}

void flushMovement(bool force=false){
    if(!changed||(!force&&uint32_t(millis()-lastPrint)<50))return;
    lastPrint=millis();
    Serial.printf("[MOUSE] dx=%+lld dy=%+lld wheel=%+lld pan=%+lld buttons=0x%04X down=0x%04X up=0x%04X pos=(%lld,%lld)\r\n",
        (long long)dx,(long long)dy,(long long)wheel,(long long)pan,buttons,pressed,released,(long long)positionX,(long long)positionY);
    dx=dy=wheel=pan=0;pressed=released=0;changed=false;
}
void cancelTransfers(){
    if(!device||cancelSent)return;
    cancelSent=true;
    if(inputPending&&claimed){usb_host_endpoint_halt(device,selected.endpoint);usb_host_endpoint_flush(device,selected.endpoint);}
                                                                                 
                                                                                
    if(controlPending){usb_host_endpoint_halt(device,0);usb_host_endpoint_flush(device,0);}
}
void requestDeviceClose(){
    if(closingDevice)return;
    flushMovement(true);closingDevice=true;state=State::Closing;cleanupAt=millis();cleanupWarning=false;cancelSent=false;
    cancelTransfers();
}
bool closeDevice(){
    if(controlPending||inputPending)return false;
    if(control){usb_host_transfer_free(control);control=nullptr;}
    if(input){usb_host_transfer_free(input);input=nullptr;}
    if(claimed){const esp_err_t e=usb_host_interface_release(client,device,selected.number);if(e!=ESP_OK)return false;claimed=false;}
    if(device){const esp_err_t e=usb_host_device_close(client,device);if(e!=ESP_OK)return false;device=nullptr;}
    closingDevice=false;gone=false;cancelSent=false;controlDone=inputDone=false;
    interfaces=USBMouseConfig::List{};interfaceIndex=0;
    buttons=pressed=released=0;dx=dy=wheel=pan=positionX=positionY=0;changed=false;
    state=stopping?State::Closing:State::Waiting;
    return true;
}
bool submitControl(uint8_t requestType,uint8_t request,uint16_t value,uint16_t length,State next){
    if(!control||controlPending||length>REPORT_LIMIT)return false;
    auto* setup=reinterpret_cast<usb_setup_packet_t*>(control->data_buffer);
    memset(control->data_buffer,0,control->data_buffer_size);
    setup->bmRequestType=requestType;setup->bRequest=request;setup->wValue=value;setup->wIndex=selected.number;setup->wLength=length;
    control->device_handle=device;control->bEndpointAddress=0;control->callback=controlComplete;
    control->context=nullptr;control->num_bytes=8+length;control->timeout_ms=0;
    controlDone=false;controlPending=true;controlAt=millis();state=next;
    const esp_err_t e=usb_host_transfer_submit_control(client,control);
    if(e!=ESP_OK){controlPending=false;error("control submit",e);return false;}
    return true;
}
void submitInput(){
    if(!input||inputPending||stopping||gone||closingDevice)return;
    input->device_handle=device;input->bEndpointAddress=selected.endpoint;input->callback=inputComplete;input->context=nullptr;
    input->num_bytes=selected.packetSize;input->timeout_ms=0;
    inputDone=false;inputPending=true;
    const esp_err_t e=usb_host_transfer_submit(input);
    if(e!=ESP_OK){inputPending=false;error("interrupt-IN submit",e);stop();}
}
void readyToRead(){
    size_t expected=0;
    for(unsigned i=0;i<layout.count;++i){const size_t n=(layout.reports[i].bits+7u)/8+(layout.reportIDs?1u:0u);if(n>expected)expected=n;}
    if(expected>selected.packetSize){Serial.println("[USB] Report exceeds one endpoint packet; this layout is unsupported.");state=State::Unsupported;return;}
    const esp_err_t e=usb_host_transfer_alloc(selected.packetSize,0,&input);
    if(e!=ESP_OK){error("mouse buffer allocation",e);stop();return;}
    state=State::Reading;packets=shortPackets=0;lastPrint=millis();
    Serial.printf("[USB] MOUSE READY: interface=%u endpoint=0x%02X packet=%u interval=%u ms; %s; wheel=%s\r\n",
        selected.number,selected.endpoint,selected.packetSize,selected.interval,layout.bootFallback?"boot protocol":"parsed HID report protocol",layout.hasWheel?"supported":"not defined");
    Serial.println("[USB] Button bits: 0=left, 1=right, 2=middle, 3+=extra. Move/click/scroll; diag stop ends test.");
    submitInput();
}
bool nextInterface();
void bootOrNext(){
    if(selected.bootMouse){
        usb_host_endpoint_clear(device,0);
        Serial.println("[USB] Report descriptor unavailable/unsupported; requesting defined 3-byte boot mode (wheel unavailable).");
        if(submitControl(0x21,0x0B,0,0,State::BootProtocol))return;
    }
    nextInterface();
}
bool nextInterface(){
    if(claimed){const esp_err_t e=usb_host_interface_release(client,device,selected.number);if(e!=ESP_OK){error("interface release",e);stop();return false;}claimed=false;}
    while(interfaceIndex<interfaces.count){
        selected=interfaces.items[interfaceIndex++];
        esp_err_t e=usb_host_interface_claim(client,device,selected.number,0);
        if(e!=ESP_OK){error("interface claim",e);continue;}
        claimed=true;layout=HIDMouse::Layout{};
        if(selected.reportLength&&selected.reportLength<=REPORT_LIMIT){
            if(submitControl(0x81,6,0x2200,selected.reportLength,State::ReportDescriptor))return true;
        }
        if(selected.bootMouse){if(submitControl(0x21,0x0B,0,0,State::BootProtocol))return true;}
        e=usb_host_interface_release(client,device,selected.number);
        if(e!=ESP_OK){error("interface release",e);stop();return false;}claimed=false;
    }
    Serial.println("[USB] Device enumerated, but no supported relative HID mouse interface. Nothing is mounted or written.");
    state=State::Unsupported;return false;
}
void openDevice(){
    const uint8_t wanted=pendingAddress;pendingAddress=0;
    const esp_err_t e=usb_host_device_open(client,wanted,&device);
    if(e!=ESP_OK){device=nullptr;error("device open (may already be unplugged)",e);state=State::Waiting;return;}
    address=wanted;gone=false;state=State::Opening;
    const usb_device_desc_t* desc=nullptr;usb_device_info_t info={};
    if(usb_host_get_device_descriptor(device,&desc)!=ESP_OK||!desc||usb_host_device_info(device,&info)!=ESP_OK){Serial.println("[USB] Device descriptor/info unavailable.");requestDeviceClose();return;}
    Serial.printf("[USB] CONNECTED address=%u VID=0x%04X PID=0x%04X speed=%s deviceClass=0x%02X\r\n",address,desc->idVendor,desc->idProduct,info.speed==USB_SPEED_LOW?"LOW (1.5M)":"FULL (12M)",desc->bDeviceClass);
    const usb_config_desc_t* config=nullptr;
    if(usb_host_get_active_config_descriptor(device,&config)!=ESP_OK||!config||config->wTotalLength>CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE||
        !USBMouseConfig::parse(reinterpret_cast<const uint8_t*>(config),config->wTotalLength,interfaces)){
        Serial.println("[USB] Configuration malformed or exceeds this SDK limit; mouse read SKIPPED.");state=State::Unsupported;return;
    }
    const unsigned powerMA=config->bMaxPower*2u;
    Serial.printf("[USB] Configuration length=%u, declared USB current=%u mA (not measured); mouse candidates=%u\r\n",config->wTotalLength,powerMA,interfaces.count);
    if(powerMA>500){Serial.println("[USB] Declared current exceeds USB2 diagnostic budget; stopping.");stop();return;}
    if(!interfaces.count){state=State::Unsupported;Serial.println("[USB] No HID mouse candidate. Use a simple wired USB mouse directly, without a hub.");return;}
    const unsigned mps=info.bMaxPacketSize0;
    if(!mps||mps>64){Serial.println("[USB] Invalid control endpoint packet size.");requestDeviceClose();return;}
    const unsigned buffer=8+((REPORT_LIMIT+mps-1)/mps)*mps;
    const esp_err_t allocation=usb_host_transfer_alloc(buffer,0,&control);
    if(allocation!=ESP_OK){error("control buffer allocation",allocation);stop();return;}
    interfaceIndex=0;nextInterface();
}
void handleControl(){
    if(!controlDone)return;controlDone=false;
    if(stopping||gone||closingDevice)return;
    if(control->status!=USB_TRANSFER_STATUS_COMPLETED){
        Serial.printf("[USB] HID control transfer: %s\r\n",transferStatus(control->status));
        if(state==State::ReportDescriptor||state==State::ReportProtocol)bootOrNext();
        else nextInterface();
        return;
    }
    if(state==State::ReportDescriptor){
        const int length=control->actual_num_bytes-8;
        if(length!=selected.reportLength||length<0||!HIDMouse::parse(control->data_buffer+8,size_t(length),layout)){bootOrNext();return;}
        if(selected.bootMouse){if(!submitControl(0x21,0x0B,1,0,State::ReportProtocol))bootOrNext();}
        else readyToRead();
    }else if(state==State::BootProtocol){HIDMouse::bootLayout(layout);readyToRead();}
    else if(state==State::ReportProtocol)readyToRead();
}
void handleInput(){
    if(!inputDone)return;inputDone=false;
    if(stopping||gone||closingDevice)return;
    if(input->status!=USB_TRANSFER_STATUS_COMPLETED){Serial.printf("[USB] Mouse input transfer: %s; stopping test.\r\n",transferStatus(input->status));stop();return;}
    if(input->actual_num_bytes<0||size_t(input->actual_num_bytes)>input->data_buffer_size){Serial.println("[USB] Invalid input length; stopping.");stop();return;}
    HIDMouse::Event event;
    const auto decoded=HIDMouse::decode(layout,input->data_buffer,size_t(input->actual_num_bytes),event);
    if(decoded==HIDMouse::Decode::Mouse){
        ++packets;
        const uint16_t next=(buttons&~event.buttonMask)|(event.buttons&event.buttonMask);
        pressed|=next&~buttons;released|=buttons&~next;
        changed|=event.x||event.y||event.wheel||event.pan||next!=buttons;
        buttons=next;dx+=event.x;dy+=event.y;wheel+=event.wheel;pan+=event.pan;positionX+=event.x;positionY+=event.y;
    }else if(decoded==HIDMouse::Decode::ShortPacket){if(++shortPackets<=3)Serial.println("[USB] Short/empty mouse report ignored; no guessed coordinates.");}
    submitInput();
}
void drain(uint32_t flags){
    if(gone&&!closingDevice){Serial.printf("[USB] DISCONNECTED address=%u, decoded reports=%lu\r\n",address,(unsigned long)packets);requestDeviceClose();}
    if(closingDevice&&!closeDevice()){
        if(!cleanupWarning&&uint32_t(millis()-cleanupAt)>3000){cleanupWarning=true;Serial.println("[USB] Waiting for transfer/interface drain; buffers retained. Use RST if cleanup cannot finish.");}
        return;
    }
    if(!stopping)return;
    if(client){const esp_err_t e=usb_host_client_deregister(client);if(e!=ESP_OK)return;client=nullptr;}
    if(!freeAll){const esp_err_t e=usb_host_device_free_all();if(e==ESP_OK||(flags&USB_HOST_LIB_EVENT_FLAGS_ALL_FREE))freeAll=true;}
    if(freeAll){
        const esp_err_t e=usb_host_uninstall();if(e!=ESP_OK)return;
        ownedHost=false;stopping=false;state=State::Off;
        Serial.println("[USB] Host stopped, stack released, J2 power OFF command. UART0/CH340 remains available.");
    }
}
}

bool start(){
    if(active()||USBStorageTest::active()){Serial.println("[USB] Test/cleanup already active.");return false;}
    S3Board::MCPState m;
    if(!S3Board::inspectMCP(m)||m.directionA!=0xCF||m.directionB!=0xCF||(m.latchA&0x10)){
        Serial.println("[USB] Start refused: MCP unavailable/config mismatch or host EN already ON.");return false;
    }
    usb_phy_status_t phy=USB_PHY_STATUS_FREE;
    const esp_err_t query=usb_phy_get_phy_status(USB_PHY_TARGET_INT,&phy);
    if(query==ESP_OK&&phy==USB_PHY_STATUS_IN_USE){Serial.println("[USB] Internal PHY is owned by another driver; test skipped.");return false;}
    if(query!=ESP_OK&&query!=ESP_ERR_INVALID_STATE){error("PHY query",query);return false;}
    if(!S3Board::diagnosticUSBHost(false)){Serial.println("[USB] Host OFF readback unavailable; start skipped.");return false;}
    usb_host_config_t config={};config.skip_phy_setup=false;config.intr_flags=ESP_INTR_FLAG_LEVEL1;
    esp_err_t e=usb_host_install(&config);
    if(e!=ESP_OK){error("host install",e);return false;}
    ownedHost=true;freeAll=false;stopping=false;gone=false;closingDevice=false;cleanupWarning=false;noDeviceWarning=false;
    pendingAddress=0;state=State::Waiting;startedAt=lastCheck=lastPrint=millis();
    usb_host_client_config_t cc={};cc.is_synchronous=false;cc.max_num_event_msg=8;cc.async.client_event_callback=clientEvent;cc.async.callback_arg=nullptr;
    e=usb_host_client_register(&cc,&client);
    if(e!=ESP_OK){client=nullptr;error("client registration",e);stop();return false;}
    if(!S3Board::diagnosticUSBHost(true)){Serial.println("[USB] Host ON readback failed; shutting down.");stop();return false;}
    Serial.println("[USB] MOUSE TEST ON: J1/CH340 -> PC; J2 -> adapter -> USB mouse. NEVER connect J2 to a PC in this mode.");
    Serial.println("[USB] U19 EN/GPA4 ON command verified; actual 5V VBUS is NOT measured. USB GPIO19/20; UART0 logs via CH340.");
    Serial.println("[USB] Waiting for a direct wired HID mouse; auto power OFF after 120 seconds. diag stop cancels.");
    return true;
}
void stop(){
    if(!ownedHost)return;
    if(!S3Board::diagnosticUSBHost(false))Serial.println("[USB] OFF command sent, but control readback is unconfirmed; check U19 EN with a meter.");
    if(stopping)return;
    stopping=true;pendingAddress=0;freeAll=false;
    if(device)requestDeviceClose();else {state=State::Closing;cleanupAt=millis();cleanupWarning=false;}
}
void poll(){
    if(!ownedHost)return;
    uint32_t flags=0;
    const esp_err_t lib=usb_host_lib_handle_events(0,&flags);
    if(lib!=ESP_OK&&lib!=ESP_ERR_TIMEOUT){error("library event processing",lib);stop();}
    if(client){const esp_err_t e=usb_host_client_handle_events(client,0);if(e!=ESP_OK&&e!=ESP_ERR_TIMEOUT){error("client event processing",e);stop();}}
    if(flags&USB_HOST_LIB_EVENT_FLAGS_ALL_FREE)freeAll=true;
    if(gone||stopping||closingDevice){
        drain(flags);
        if(ownedHost&&stopping&&!cleanupWarning&&uint32_t(millis()-cleanupAt)>3000){
            cleanupWarning=true;Serial.println("[USB] Host shutdown still pending; J2 OFF command already sent. Resources retained; use RST if needed.");
        }
        return;
    }
    const uint32_t now=millis();
    if(uint32_t(now-startedAt)>=SESSION_MS){Serial.println("[USB] 120-second session limit reached.");stop();return;}
    if(uint32_t(now-lastCheck)>=1000){
        lastCheck=now;S3Board::MCPState m;
        if(!S3Board::inspectMCP(m)||!(m.latchA&0x10)){Serial.println("[USB] Host enable readback lost; stopping.");stop();return;}
    }
    if(controlPending&&uint32_t(now-controlAt)>CONTROL_MS){Serial.println("[USB] Control request timeout; canceling without freeing in-flight memory.");stop();return;}
    if(!device&&pendingAddress)openDevice();
    handleControl();handleInput();flushMovement();
    if(!noDeviceWarning&&!device&&uint32_t(now-startedAt)>5000){noDeviceWarning=true;Serial.println("[USB] No enumerated device yet. Check real 5V rail/U19, adapter, D+/D- and mouse. This does not identify a failed component.");}
}
bool active(){return ownedHost;}
const char* status(){
    if(stopping||closingDevice)return "USB mouse: cleaning up";
    switch(state){case State::Off:return "USB mouse: OFF";case State::Reading:return "USB mouse: reading HID";case State::Unsupported:return "USB device: unsupported HID";default:return "USB mouse: waiting/setup";}
}
}
#endif
