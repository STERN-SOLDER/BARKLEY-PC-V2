#pragma once
#include <stdint.h>
namespace ChargingIcon {
constexpr uint16_t GREEN=0x07E0;
inline bool active(bool batteryValid,bool chargerValid,bool charging,bool full){return batteryValid&&chargerValid&&charging&&!full;}
inline int filling(int width,uint8_t percent,bool animated,uint32_t now){
 if(width<1)return 0;
 if(!animated)return width*(percent>100?100:percent)/100;
 const uint32_t phase=now%2000u;
 return int(uint32_t(width)*(phase<1600u?phase:1600u)/1600u);
}
template<class G>void draw(G& g,int x,int y,int w,int h,uint16_t color,bool valid,uint8_t percent,bool animated,uint32_t now){
 g.fillRect(x,y,w+2,h,0);g.drawRect(x,y,w,h,color);g.fillRect(x+w,y+h/3,2,h/3,color);
 if(valid){int fill=filling(w-4,percent,animated,now);if(fill)g.fillRect(x+2,y+2,fill,h-4,color);}
 else{g.drawLine(x+3,y+2,x+w-4,y+h-3,color);g.drawLine(x+w-4,y+2,x+3,y+h-3,color);}
}
}
