#include "mp3_speaker.h"
#include "s3_board.h"
#include "system_settings.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <atomic>
#include <stdio.h>
namespace MP3Speaker {
namespace {
Reader reader=nullptr;SemaphoreHandle_t lock=nullptr;
bool workerStarted=false;
std::atomic<bool> stopping{false},workerExited{false};
std::atomic<bool> active(false);std::atomic<int> fault(0);
std::atomic<uint32_t> lastProgress(0);
constexpr uint32_t STALL_MS=2000;
bool installed=false,available=false,amp=false;char problem[80]={};
uint32_t lastPowerCheck=0;
uint8_t powerFailures=0;
uint8_t block[1024];size_t pending=0,offset=0;
void run(void*){
 for(;!stopping.load();){
  xSemaphoreTake(lock,portMAX_DELAY);
  if(active.load()){
   if(!pending){int32_t n=reader?reader(block,sizeof(block)):0;if(n<0||n>int(sizeof(block))||(n&3)){fault.store(ESP_ERR_INVALID_SIZE);active.store(false);}else{pending=size_t(n);offset=0;}}
   if(pending&&active.load()){
    size_t written=0;esp_err_t e=i2s_write(I2S_NUM_0,block+offset,pending,&written,pdMS_TO_TICKS(20));
    if(written>pending||(written&3)){fault.store(ESP_ERR_INVALID_SIZE);active.store(false);}
    else if(e!=ESP_OK&&e!=ESP_ERR_TIMEOUT){fault.store(e);active.store(false);}
    else{
                                                                                 
     offset+=written;pending-=written;
     if(written)lastProgress.store(millis());
     else if(uint32_t(millis()-lastProgress.load())>=STALL_MS){fault.store(ESP_ERR_TIMEOUT);active.store(false);}
    }
   }
  }
  xSemaphoreGive(lock);vTaskDelay(1);
 }
                                                                         
                                                                                
 workerExited.store(true);
 vTaskDelete(nullptr);
}
void describe(const char* stage,esp_err_t e){snprintf(problem,sizeof(problem),"%s: %s",stage,esp_err_to_name(e));}
}
bool begin(Reader callback){
 stop();problem[0]=0;fault.store(0);reader=callback;
 if(!reader||!S3Board::ready()){snprintf(problem,sizeof(problem),"Audio board / reader unavailable");return false;}
 if(!S3Board::diagnosticAmp(false)){snprintf(problem,sizeof(problem),"Audio OFF: %.64s",S3Board::outputError());return false;}
 lock=xSemaphoreCreateMutex();if(!lock){snprintf(problem,sizeof(problem),"No RAM for I2S lock");return false;}
 i2s_config_t config={};config.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);config.sample_rate=RATE;
 config.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;config.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
 config.communication_format=I2S_COMM_FORMAT_STAND_I2S;config.intr_alloc_flags=0;
 config.dma_buf_count=8;config.dma_buf_len=256;config.tx_desc_auto_clear=true;
 esp_err_t e=i2s_driver_install(I2S_NUM_0,&config,0,nullptr);
 if(e!=ESP_OK){describe("I2S install",e);stop();return false;}installed=true;
 i2s_pin_config_t pins={};pins.bck_io_num=1;pins.ws_io_num=2;pins.data_out_num=14;pins.data_in_num=I2S_PIN_NO_CHANGE;pins.mck_io_num=I2S_PIN_NO_CHANGE;
 e=i2s_set_pin(I2S_NUM_0,&pins);if(e==ESP_OK)e=i2s_stop(I2S_NUM_0);if(e==ESP_OK)e=i2s_zero_dma_buffer(I2S_NUM_0);
 if(e!=ESP_OK){describe("I2S configure",e);stop();return false;}
 stopping.store(false);workerExited.store(false);
 if(xTaskCreatePinnedToCore(run,"mp3-speaker",4096,nullptr,3,nullptr,0)!=pdPASS){snprintf(problem,sizeof(problem),"No RAM for speaker task");stop();return false;}
 workerStarted=true;available=true;return true;
}
bool setPlaying(bool on){
 if(!available||!lock)return false;
                                                                                     
 if(on&&(SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())){if(active.load()||amp)setPlaying(false);return false;}
 if(on&&fault.load())return false;
 if(on==active.load()&&on==amp)return true;
 active.store(false);xSemaphoreTake(lock,portMAX_DELAY);
 pending=offset=0;esp_err_t e=i2s_stop(I2S_NUM_0);if(e==ESP_OK)e=i2s_zero_dma_buffer(I2S_NUM_0);
                                                                      
 bool ok=S3Board::diagnosticAmp(false);amp=false;
 if(on&&e==ESP_OK&&ok){e=i2s_start(I2S_NUM_0);if(e==ESP_OK){ok=S3Board::diagnosticAmp(true);amp=ok;}}
 if(e!=ESP_OK||!ok){if(e!=ESP_OK)describe("I2S start/stop",e);else snprintf(problem,sizeof(problem),"Audio ON: %.65s",S3Board::outputError());S3Board::diagnosticAmp(false);amp=false;i2s_stop(I2S_NUM_0);available=false;}
 if(on&&e==ESP_OK&&ok){lastPowerCheck=millis();powerFailures=0;lastProgress.store(lastPowerCheck);problem[0]=0;}
 active.store(on&&e==ESP_OK&&ok);xSemaphoreGive(lock);return e==ESP_OK&&ok;
}
void poll(){
 if((SystemSettings::energySaving()||!SystemSettings::peripheral5VEnabled())&&(active.load()||amp))setPlaying(false);
 if(active.load()&&uint32_t(millis()-lastProgress.load())>=STALL_MS){fault.store(ESP_ERR_TIMEOUT);active.store(false);}
                                                                            
                                                                     
 if(active.load()&&amp&&uint32_t(millis()-lastPowerCheck)>=1000){
  lastPowerCheck=millis();
  if(S3Board::diagnosticAmp(true))powerFailures=0;
  else if(++powerFailures>=3){
   char reason[64];snprintf(reason,sizeof(reason),"%.63s",S3Board::outputError());setPlaying(false);available=false;snprintf(problem,sizeof(problem),"Audio power: %.63s",reason);
  }
 }
 int code=fault.load();if(!code)return;
 if(available){setPlaying(false);available=false;describe("Speaker DMA",esp_err_t(code));}
}
void stop(){
 active.store(false);
 if(workerStarted){
                                                                            
                                                                      
  stopping.store(true);
  while(!workerExited.load())vTaskDelay(1);
  workerStarted=false;
 }
 if(amp)S3Board::diagnosticAmp(false);amp=false;
 if(installed){i2s_stop(I2S_NUM_0);i2s_zero_dma_buffer(I2S_NUM_0);i2s_driver_uninstall(I2S_NUM_0);installed=false;}
 if(lock){vSemaphoreDelete(lock);lock=nullptr;}
 pending=offset=0;available=false;reader=nullptr;
}
bool ready(){return available;}bool playing(){return active.load();}const char* error(){return problem;}
}
