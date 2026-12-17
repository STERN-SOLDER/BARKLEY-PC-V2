#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "app_boot.h"
#include "keypad.h"
#include <cassert>
esp_partition_t shell{0x10000,0x400000,16},app{0x410000,0x400000,17};
const esp_partition_t* running=&app;const esp_partition_t* selected=nullptr;
bool validRole=true,bootFail=false;unsigned handoffs=0,restarts=0;KeypadMock Keypad;
const esp_partition_t* esp_ota_get_running_partition(){return running;}
const esp_partition_t* esp_partition_find_first(int type,int subtype,const char* name){assert(type==0&&subtype==16&&!strcmp(name,"app0"));return &shell;}
esp_err_t esp_ota_get_partition_description(const esp_partition_t* p,esp_app_desc_t* d){assert(p==&shell);*d={};strcpy(d->project_name,validRole?"STERN_SHELL_V1":"WRONG");return 0;}
esp_err_t esp_ota_set_boot_partition(const esp_partition_t* p){assert(p==&shell);if(bootFail)return -1;selected=p;return 0;}
void KeypadMock::prepareHandoff(){assert(selected==&shell);++handoffs;}
void esp_restart(){assert(selected==&shell&&handoffs==restarts+1);++restarts;throw Restarted();}
int main(){char error[150];
 assert(AppBoot::armShellReturn(error,sizeof(error))&&handoffs==0&&restarts==0);                                               
 validRole=false;assert(!AppBoot::returnToShell(error,sizeof(error))&&handoffs==0);validRole=true;
 bootFail=true;assert(!AppBoot::returnToShell(error,sizeof(error))&&handoffs==0);bootFail=false;
 app.address=0x10000;assert(!AppBoot::returnToShell(error,sizeof(error))&&handoffs==0);app.address=0x410000;
 for(unsigned i=0;i<40;++i){selected=nullptr;try{AppBoot::returnToShell(error,sizeof(error));assert(false);}catch(Restarted&){}assert(handoffs==i+1&&restarts==i+1);}
 puts("PASS actual AppBoot: arm preserves keyboard, every valid return hands off AFTER boot selection and BEFORE restart, failure keeps input active,40 returns");}
