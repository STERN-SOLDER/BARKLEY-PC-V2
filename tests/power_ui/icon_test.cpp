#include "charging_icon.h"
#include <cassert>
#include <cstdio>
#include <set>
struct G {unsigned nonblack=0;uint16_t last=0;bool palette=true;void check(int x,int y,int w,int h,int c){assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=20&&y+h<=9);if(palette)assert(c<16);if(c){++nonblack;last=c;}}
 void fillRect(int x,int y,int w,int h,int c){check(x,y,w,h,c);}void drawRect(int x,int y,int w,int h,int c){check(x,y,w,h,c);}void drawLine(int x,int y,int xx,int yy,int c){check(x,y,xx-x+1,1,c);(void)yy;}
};
int main(){
 for(int flags=0;flags<16;++flags)assert(ChargingIcon::active(flags&1,flags&2,flags&4,flags&8)==(flags==7));
 std::set<int> widths;for(uint32_t t=0;t<2000;t+=40){int n=ChargingIcon::filling(14,75,true,t);assert(n>=0&&n<=14);widths.insert(n);G g;ChargingIcon::draw(g,0,0,18,9,3,true,75,true,t);assert(g.nonblack&&g.last==3);}
 assert(widths.size()==15&&ChargingIcon::filling(14,75,false,10000)==10&&ChargingIcon::filling(14,255,false,0)==14);
 for(uint32_t t:{0u,0xffffffffu}){G g;g.palette=false;ChargingIcon::draw(g,0,0,18,9,ChargingIcon::GREEN,true,75,true,t);assert(g.last==0x7e0);}
 puts("PASS charging icon: charge/full/invalid gating, all15 fill positions, exact green palette/direct colors,20x9 bounds, real-SOC static fallback and millis rollover");
}
