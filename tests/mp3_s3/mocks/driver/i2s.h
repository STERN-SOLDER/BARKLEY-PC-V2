#pragma once
#include "sdk.h"
using esp_err_t=int;using i2s_mode_t=int;
constexpr int ESP_OK=0,ESP_ERR_INVALID_SIZE=1,ESP_ERR_TIMEOUT=2,I2S_NUM_0=0,I2S_MODE_MASTER=1,I2S_MODE_TX=2,I2S_BITS_PER_SAMPLE_16BIT=16,I2S_CHANNEL_FMT_RIGHT_LEFT=1,I2S_COMM_FORMAT_STAND_I2S=1,I2S_PIN_NO_CHANGE=-1;
inline const char* esp_err_to_name(int x){return x?"MOCK_ERROR":"ESP_OK";}
struct i2s_config_t{int mode,sample_rate,bits_per_sample,channel_format,communication_format,intr_alloc_flags,dma_buf_count,dma_buf_len;bool tx_desc_auto_clear;};
struct i2s_pin_config_t{int bck_io_num,ws_io_num,data_out_num,data_in_num,mck_io_num;};
inline bool installed=false,started=false,installFail=false,pinsFail=false,startFail=false,writeFail=false;inline unsigned uninstalls=0;inline std::vector<uint8_t> transmitted;
inline bool writeTimeout=false,writeStall=false;
inline int i2s_driver_install(int,i2s_config_t* c,int,void*){assert(c->sample_rate==44100&&c->bits_per_sample==16&&c->dma_buf_count==8&&c->dma_buf_len==256);if(installFail)return 1;assert(!installed);installed=true;return 0;}
inline int i2s_set_pin(int,i2s_pin_config_t* p){assert(p->bck_io_num==1&&p->ws_io_num==2&&p->data_out_num==14&&p->data_in_num==-1&&p->mck_io_num==-1);return pinsFail?1:0;}
inline int i2s_stop(int){assert(installed);started=false;return 0;}inline int i2s_start(int){assert(installed);if(startFail)return 1;started=true;return 0;}
inline int i2s_zero_dma_buffer(int){assert(installed);return 0;}inline int i2s_driver_uninstall(int){assert(installed);++uninstalls;installed=started=false;return 0;}
inline int i2s_write(int,const void* p,size_t n,size_t* written,unsigned timeout){assert(installed&&started&&n%4==0&&timeout==20);if(writeFail){*written=0;return 1;}*written=writeStall?0:min(n,size_t(128));const auto* q=(const uint8_t*)p;transmitted.insert(transmitted.end(),q,q+*written);return writeTimeout?ESP_ERR_TIMEOUT:0;}
