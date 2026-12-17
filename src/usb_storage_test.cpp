#include <Arduino.h>
#include "diagnostics_config.h"
#if CONFIG_IDF_TARGET_ESP32S3 && BPC_ENABLE_DIAGNOSTICS
#include "usb_storage_test.h"
#include "usb_storage_protocol.h"
#include "usb_mouse_test.h"
#include "s3_board.h"
#include <usb/usb_host.h>
#include <esp_private/usb_phy.h>

#if ARDUINO_USB_CDC_ON_BOOT
#error "USB storage test needs UART0/CH340; J2 is the host."
#endif

namespace USBStorageTest {
namespace {
using USBStorageProtocol::Command;
enum class Phase { Off, Waiting, CBW, Data, CSW, Retry, Closing };
Phase phase=Phase::Off;
usb_host_client_handle_t client=nullptr;
usb_device_handle_t device=nullptr;
usb_transfer_t* transfer=nullptr;
USBStorageProtocol::Interface selected;
bool owned=false,stopping=false,claimed=false,gone=false,pending=false,done=false;
bool closing=false,cancelSent=false,allFree=false,warned=false,noDevice=false;
uint8_t wanted=0;
uint32_t startedAt=0,submittedAt=0,cleanupAt=0,lastCheck=0,retryAt=0,tag=0,blockSize=512;
uint32_t expected=0,received=0;
uint64_t capacityBytes=0;
unsigned retries=0;
Command command=Command::Inquiry,failedCommand=Command::Ready;
uint8_t response[4096];

void error(const char* operation,esp_err_t e){Serial.printf("[USB STORAGE] %s: %s\r\n",operation,esp_err_to_name(e));}
void event(const usb_host_client_event_msg_t* e,void*){
    if(e->event==USB_HOST_CLIENT_EVENT_NEW_DEV&&!stopping&&!device)wanted=e->new_dev.address;
    if(e->event==USB_HOST_CLIENT_EVENT_DEV_GONE&&e->dev_gone.dev_hdl==device)gone=true;
}
void complete(usb_transfer_t*){pending=false;done=true;}
void fail(const char* why){Serial.printf("[USB STORAGE] %s; test stopped, no media writes.\r\n",why);stop();}
void cancel(){
    if(!pending||!device||cancelSent)return;
    cancelSent=true;
    usb_host_endpoint_halt(device,transfer->bEndpointAddress);
    usb_host_endpoint_flush(device,transfer->bEndpointAddress);
}
void requestClose(){
    if(closing)return;
    closing=true;phase=Phase::Closing;cleanupAt=millis();warned=false;cancelSent=false;cancel();
}
bool closeDevice(){
    if(pending)return false;                                                     
    if(transfer){usb_host_transfer_free(transfer);transfer=nullptr;}
    if(claimed){if(usb_host_interface_release(client,device,selected.number)!=ESP_OK)return false;claimed=false;}
    if(device){if(usb_host_device_close(client,device)!=ESP_OK)return false;device=nullptr;}
    closing=gone=done=cancelSent=false;
    phase=stopping?Phase::Closing:Phase::Waiting;
    return true;
}
bool submit(uint8_t endpoint,uint32_t length,Phase next){
    if(!transfer||pending||length>transfer->data_buffer_size){fail("Invalid bounded transfer length");return false;}
    transfer->device_handle=device;transfer->bEndpointAddress=endpoint;
    transfer->callback=complete;transfer->context=nullptr;transfer->timeout_ms=0;
    transfer->num_bytes=length;done=false;pending=true;submittedAt=millis();phase=next;
    const esp_err_t e=usb_host_transfer_submit(transfer);
    if(e!=ESP_OK){pending=false;error("submit",e);stop();return false;}
    return true;
}
void beginCommand(Command c){
    command=c;received=0;expected=USBStorageProtocol::transferLength(c,blockSize);
    memset(response,0,sizeof(response));
    if(!USBStorageProtocol::cbw(transfer->data_buffer,c,++tag,blockSize)){fail("Unsupported read command");return;}
    submit(selected.out,31,Phase::CBW);
}
void readStatus(){submit(selected.in,selected.inMPS>=13?selected.inMPS:16,Phase::CSW);}
void printIdentity(){
    char vendor[9]={},product[17]={},revision[5]={};
    for(unsigned i=0;i<28;++i){const uint8_t c=response[8+i];const char safe=c>=32&&c<127?char(c):'?';
        if(i<8)vendor[i]=safe;else if(i<24)product[i-8]=safe;else revision[i-24]=safe;}
    Serial.printf("[USB STORAGE] INQUIRY: vendor='%s' product='%s' revision='%s' removable=%s\r\n",vendor,product,revision,response[1]&0x80?"YES":"NO");
}
void finishedCommand(uint8_t status){
    if(status){
        if(command==Command::Sense){fail("REQUEST SENSE failed");return;}
        failedCommand=command;beginCommand(Command::Sense);return;
    }
    switch(command){
    case Command::Inquiry:
        if(received!=36||(response[0]&0xE0)||(response[0]&31)!=0||response[4]<31){fail("Not a supported direct-access disk / short INQUIRY");return;}
        printIdentity();retries=0;beginCommand(Command::Ready);break;
    case Command::Ready:beginCommand(Command::Capacity);break;
    case Command::Sense: {
        if(received<14||response[7]<6||((response[0]&0x7F)!=0x70&&(response[0]&0x7F)!=0x71)){fail("Unsupported sense format");return;}
        const unsigned key=response[2]&15;
        Serial.printf("[USB STORAGE] SCSI command 0x%02X failed: sense=%u ASC=0x%02X ASCQ=0x%02X\r\n",USBStorageProtocol::opcode(failedCommand),key,response[12],response[13]);
        if(failedCommand==Command::Ready&&(key==2||key==6)&&++retries<=5){retryAt=millis();phase=Phase::Retry;}
        else fail("Device/media not ready or read command rejected");
        break;
    }
    case Command::Capacity:
        if(!USBStorageProtocol::capacity(response,received,blockSize,capacityBytes)){fail("Unsupported capacity (READ CAPACITY16 needed or invalid block size)");return;}
        Serial.printf("[USB STORAGE] CAPACITY: %llu bytes (%llu MiB), block=%lu bytes; LUN 0\r\n",(unsigned long long)capacityBytes,(unsigned long long)(capacityBytes/1048576),(unsigned long)blockSize);
        beginCommand(Command::Sector0);break;
    case Command::Sector0: {
        if(received!=blockSize){fail("Short sector read");return;}
        uint32_t fingerprint=2166136261u;
        for(unsigned i=0;i<received;++i){fingerprint^=response[i];fingerprint*=16777619u;}
        Serial.printf("[USB STORAGE] PASS: sector 0 read, %lu bytes, FNV1a=0x%08lX, boot signature 55AA=%s\r\n",(unsigned long)received,(unsigned long)fingerprint,response[510]==0x55&&response[511]==0xAA?"YES":"NO");
        Serial.println("[USB STORAGE] Enumeration/capacity/sample read verified. Filesystem NOT mounted; no files read, created or changed. This is not a full-media integrity test.");
        stop();break;
    }
    }
}
void handleTransfer(){
    if(!done)return;
    done=false;
    if(stopping||closing||gone)return;
    if(transfer->status!=USB_TRANSFER_STATUS_COMPLETED){
        Serial.printf("[USB STORAGE] Transfer status=%u. STALL/transport recovery is not attempted; replug to retry.\r\n",unsigned(transfer->status));stop();return;
    }
    if(transfer->actual_num_bytes<0||size_t(transfer->actual_num_bytes)>transfer->data_buffer_size){fail("Invalid returned length");return;}
    const uint32_t n=transfer->actual_num_bytes;
    if(phase==Phase::CBW){
        if(n!=31){fail("Short CBW");return;}
        if(!expected){readStatus();return;}
        const uint32_t rounded=((expected+selected.inMPS-1)/selected.inMPS)*selected.inMPS;
        submit(selected.in,rounded,Phase::Data);
    }else if(phase==Phase::Data){
        if(n>expected){fail("More data than requested");return;}
        received=n;memcpy(response,transfer->data_buffer,n);readStatus();
    }else if(phase==Phase::CSW){
        uint8_t status=0;
        if(!USBStorageProtocol::csw(transfer->data_buffer,n,tag,expected,received,status)){fail("Invalid CSW signature/tag/residue/status");return;}
        finishedCommand(status);
    }
}
void openDevice(){
    const uint8_t address=wanted;wanted=0;
    esp_err_t e=usb_host_device_open(client,address,&device);
    if(e!=ESP_OK){device=nullptr;error("device open",e);return;}
    usb_device_info_t info={};const usb_device_desc_t* d=nullptr;const usb_config_desc_t* c=nullptr;
    if(usb_host_device_info(device,&info)!=ESP_OK||usb_host_get_device_descriptor(device,&d)!=ESP_OK||!d){fail("Descriptor read failed");return;}
    Serial.printf("[USB STORAGE] CONNECTED address=%u VID=0x%04X PID=0x%04X speed=%s\r\n",address,d->idVendor,d->idProduct,info.speed==USB_SPEED_FULL?"FULL 12M":"LOW");
    if(info.speed!=USB_SPEED_FULL){fail("Storage requires full-speed USB");return;}
    if(usb_host_get_active_config_descriptor(device,&c)!=ESP_OK||!c||c->wTotalLength>CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE||
        !USBStorageProtocol::parse(reinterpret_cast<const uint8_t*>(c),c->wTotalLength,selected)){fail("No supported MSC/SCSI Bulk-Only interface (or descriptor exceeds SDK limit)");return;}
    Serial.printf("[USB STORAGE] Interface=%u bulk IN=0x%02X OUT=0x%02X, declared current=%u mA (not measured)\r\n",selected.number,selected.in,selected.out,c->bMaxPower*2u);
    if(c->bMaxPower*2u>500){fail("Declared current exceeds diagnostic budget");return;}
    e=usb_host_interface_claim(client,device,selected.number,0);
    if(e!=ESP_OK){error("interface claim",e);stop();return;}claimed=true;
    e=usb_host_transfer_alloc(4096,0,&transfer);
    if(e!=ESP_OK){transfer=nullptr;error("transfer allocation",e);stop();return;}
    retries=0;blockSize=512;capacityBytes=0;beginCommand(Command::Inquiry);
}
void drain(uint32_t flags){
    if(gone&&!closing){Serial.println("[USB STORAGE] Disconnected before test completed; no PASS.");requestClose();}
    if(closing&&!closeDevice())return;
    if(!stopping)return;
    if(client){if(usb_host_client_deregister(client)!=ESP_OK)return;client=nullptr;}
    if(!allFree){const esp_err_t e=usb_host_device_free_all();if(e==ESP_OK||(flags&USB_HOST_LIB_EVENT_FLAGS_ALL_FREE))allFree=true;}
    if(allFree&&usb_host_uninstall()==ESP_OK){owned=stopping=false;phase=Phase::Off;Serial.println("[USB STORAGE] Host released; J2 power OFF command. CH340 console remains available.");}
}
}
bool start(){
    if(owned||USBMouseTest::active()){Serial.println("[USB STORAGE] Another USB test/cleanup is active.");return false;}
    S3Board::MCPState m;
    if(!S3Board::inspectMCP(m)||m.directionA!=0xCF||m.directionB!=0xCF||(m.latchA&0x10)){Serial.println("[USB STORAGE] MCP config/readback invalid or host already enabled; skipped.");return false;}
    usb_phy_status_t phy=USB_PHY_STATUS_FREE;const esp_err_t q=usb_phy_get_phy_status(USB_PHY_TARGET_INT,&phy);
    if((q==ESP_OK&&phy==USB_PHY_STATUS_IN_USE)||(q!=ESP_OK&&q!=ESP_ERR_INVALID_STATE)){Serial.println("[USB STORAGE] USB PHY already owned or unavailable; skipped.");return false;}
    if(!S3Board::diagnosticUSBHost(false))return false;
    usb_host_config_t config={};config.intr_flags=ESP_INTR_FLAG_LEVEL1;
    esp_err_t e=usb_host_install(&config);if(e!=ESP_OK){error("host install",e);return false;}
    owned=true;stopping=gone=closing=pending=done=claimed=cancelSent=allFree=warned=noDevice=false;
    wanted=0;phase=Phase::Waiting;startedAt=lastCheck=millis();
    usb_host_client_config_t cc={};cc.max_num_event_msg=8;cc.async.client_event_callback=event;
    e=usb_host_client_register(&cc,&client);
    if(e!=ESP_OK){client=nullptr;error("client register",e);stop();return false;}
    if(!S3Board::diagnosticUSBHost(true)){fail("Host ON readback failed");return false;}
    Serial.println("[USB STORAGE] READ-ONLY TEST: J1/CH340 -> PC/PuTTY; J2 -> adapter -> USB flash drive. NEVER connect J2 to a PC/charger in host mode.");
    Serial.println("[USB STORAGE] Waiting up to 120 seconds; LUN 0, MSC Bulk-Only only. diag stop cancels. No disk write/format commands.");
    return true;
}
void stop(){
    if(!owned)return;
    if(!S3Board::diagnosticUSBHost(false))Serial.println("[USB STORAGE] J2 OFF sent; readback unconfirmed. Check U19 EN with a meter.");
    if(stopping)return;
    stopping=true;wanted=0;allFree=false;
    if(device)requestClose();else{phase=Phase::Closing;cleanupAt=millis();warned=false;}
}
void poll(){
    if(!owned)return;
    uint32_t flags=0;const esp_err_t e=usb_host_lib_handle_events(0,&flags);
    if(e!=ESP_OK&&e!=ESP_ERR_TIMEOUT){error("host events",e);stop();}
    if(client){const esp_err_t ce=usb_host_client_handle_events(client,0);if(ce!=ESP_OK&&ce!=ESP_ERR_TIMEOUT){error("client events",ce);stop();}}
    if(flags&USB_HOST_LIB_EVENT_FLAGS_ALL_FREE)allFree=true;
    const uint32_t now=millis();
    if(gone||stopping||closing){
        drain(flags);
        if(owned&&!warned&&uint32_t(now-cleanupAt)>3000){warned=true;Serial.println("[USB STORAGE] Cleanup pending; buffers retained until callbacks. Use RST if needed.");}
        return;
    }
    if(uint32_t(now-startedAt)>=120000){Serial.println("[USB STORAGE] Session timeout; no completed read test.");stop();return;}
    if(uint32_t(now-lastCheck)>=1000){lastCheck=now;S3Board::MCPState m;if(!S3Board::inspectMCP(m)||!(m.latchA&0x10)){fail("Host enable readback lost");return;}}
    if(pending&&uint32_t(now-submittedAt)>3000){fail("Bulk transfer timeout");return;}
    if(!device&&wanted)openDevice();
    if(!noDevice&&!device&&uint32_t(now-startedAt)>10000){noDevice=true;Serial.println("[USB STORAGE] No device yet; check adapter, VBUS and USB D+/D-. This alone does not identify the faulty component.");}
    if(phase==Phase::Retry&&uint32_t(now-retryAt)>=250)beginCommand(Command::Ready);
    handleTransfer();
}
bool active(){return owned;}
const char* status(){return owned?"USB storage diagnostic active":"USB storage diagnostic OFF";}
}
#endif
