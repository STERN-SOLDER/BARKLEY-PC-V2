#pragma once
#include <stddef.h>
#include <string.h>
                                                                                 
namespace ShellConsole {
enum class Action {None,Reboot,KeypadReset,KeypadStatus,KeypadTest,KeypadStop,KeypadGPIO,KeypadFIFO,KeypadAuto};
inline Action parse(const char* raw){
 if(!raw)return Action::None;char text[33];size_t n=0;bool gap=false;
 for(size_t i=0;raw[i];++i){unsigned char c=raw[i];if(c==' '||c=='\t'||c=='\r'||c=='\n'){gap=n>0;continue;}
  if(n+(gap?1:0)>=sizeof(text)-1)return Action::None;if(gap){text[n++]=' ';gap=false;}
  text[n++]=c>='A'&&c<='Z'?char(c+'a'-'A'):char(c);
 }
 text[n]=0;
 if(!strcmp(text,"reboot")||!strcmp(text,"rst"))return Action::Reboot;
 if(!strcmp(text,"keypad reset"))return Action::KeypadReset;
 if(!strcmp(text,"keypad status"))return Action::KeypadStatus;
 if(!strcmp(text,"keypad test"))return Action::KeypadTest;
 if(!strcmp(text,"keypad gpio"))return Action::KeypadGPIO;
 if(!strcmp(text,"keypad fifo"))return Action::KeypadFIFO;
 if(!strcmp(text,"keypad auto"))return Action::KeypadAuto;
 if(!strcmp(text,"keypad stop"))return Action::KeypadStop;
 return Action::None;
}
}
