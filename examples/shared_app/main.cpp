                                                                                
#include "hardware.h"
#include "keypad.h"
#include "app_boot.h"
#include "system_ui.h"
#include "system_settings.h"
#include "clock_service.h"
#include "ui_theme.h"
#include "s3_board.h"
#include "status_led.h"
namespace {char error[96]={};bool armed=false;uint32_t revision=UINT32_MAX;}
void setup(){
 Serial.begin(115200);armed=AppBoot::armShellReturn(error,sizeof(error));
 if(!armed){Serial.println(error);return;}
 SystemSettings::begin();ClockService::begin();initDisplays();Keypad.begin();
 Keypad.setInputContext(BPCInput::Context::Default);
}
void loop(){
 SystemUI::Frame systemFrame;                                                   
 if(!armed)return;
 if(revision!=SystemSettings::revision()){
  revision=SystemSettings::revision();const auto& palette=UITheme::load();
  SystemUI::theme(palette.light);
                                                                        
 }
 BPCInput::Event e;
 if(Keypad.readInput(e)&&e.pressed()){
  if(e.key==KEY_ESC){
   S3Board::cancelMenuHaptic();S3Board::diagnosticAmp(false);
   S3Board::diagnosticUSBHost(false);StatusLED::endTest();
   if(!AppBoot::returnToShell(error,sizeof(error)))Serial.println(error);
  }else if(e.source==BPCInput::Source::Encoder){
                                                                            
                                                                      
  }
 }
 if(!displaysReady())return;
                                                                               
                                                                             
}
