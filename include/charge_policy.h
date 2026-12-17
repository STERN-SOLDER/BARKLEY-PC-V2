#pragma once
#include <stdint.h>
namespace ChargePolicy {
                                                                                
struct State {
 bool hold=false,known=false,cable=false,armed=false,fresh=false;
 bool allow(uint8_t ceiling,bool valid,uint16_t soc,bool connectionKnown,bool connected){
  fresh=false;
  if(connectionKnown){
   if(!connected){known=true;cable=false;armed=true;}
   else if(!known||!cable){fresh=armed;hold=!armed;known=true;cable=true;armed=false;}
  }
  if(!ceiling){hold=false;return true;}
  if(valid&&soc>=ceiling*256)hold=true;
  return connectionKnown&&connected&&valid&&!hold;
 }
 bool allow(bool limited,bool valid,uint16_t soc,bool known,bool cable){return allow(uint8_t(limited?80:0),valid,soc,known,cable);}
};
}
