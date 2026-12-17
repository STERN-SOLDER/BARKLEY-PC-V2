#pragma once
#include "shell_console.h"
#include "keypad.h"
#include "system_ui.h"
                                                                                
                                                                               
namespace AppKeyboardConsole {
inline bool poll(void (*legacy)(char)=nullptr){
#if CONFIG_IDF_TARGET_ESP32S3
 static char buffer[96]={};static unsigned used=0;static bool cr=false,overflow=false;
 bool changed=false;
 for(unsigned n=0;n<64&&Serial.available();++n){
  const char ch=Serial.read();
  if(ch=='\r'||ch=='\n'){
   if(ch=='\n'&&cr){cr=false;continue;}cr=ch=='\r';buffer[used]=0;
   if(overflow)Serial.println("Command too long; discarded.");
   else if(used){
    const auto action=ShellConsole::parse(buffer);
    if(action==ShellConsole::Action::KeypadStatus){
     Serial.printf("Keyboard saved=%s active=%s ready=%u; %s\r\n",KeyboardBackend::name(Keypad.backendMode()),Keypad.gpioRecovery()?"GPIO":"FIFO",Keypad.ready(),Keypad.backendStatus());
    }else if(action==ShellConsole::Action::KeypadGPIO||action==ShellConsole::Action::KeypadFIFO||action==ShellConsole::Action::KeypadAuto){
     Serial.println(KeyboardBackend::warning());
     const auto mode=action==ShellConsole::Action::KeypadAuto?KeyboardBackend::Mode::Automatic:action==ShellConsole::Action::KeypadGPIO?KeyboardBackend::Mode::GPIO:KeyboardBackend::Mode::FIFO;
     const bool ok=Keypad.setBackend(mode);changed=true;
     Serial.println(ok?"Keyboard selection saved and started.":"Keyboard save/start failed. Run keypad status; recovery: keypad gpio.");
    }else if(action==ShellConsole::Action::KeypadReset){changed=true;Serial.println(Keypad.begin()?"Keyboard restarted.":"Keyboard setup failed. Recovery: keypad gpio.");}
    else if(!SystemUI::serialCommand(buffer))Serial.println("Commands: keypad gpio | keypad fifo | keypad auto | keypad status | keypad reset");
   }
   used=0;overflow=false;
  }else{
   cr=false;
   if(legacy&&!used&&!overflow&&(ch=='q'||ch=='r')){legacy(ch);continue;}
   if(ch=='\b'||ch==127){if(!overflow&&used)--used;}
   else if(ch>=32&&ch<=126&&!overflow){if(used<sizeof(buffer)-1)buffer[used++]=ch;else overflow=true;}
  }
 }
 return changed;
#else
 (void)legacy;return false;
#endif
}
}
