#pragma once
#include "wheel_raster.h"
#include <qrcode.h>
#include <initializer_list>
namespace StyledQR {
constexpr int VERSION=4,SIZE=33,SCALE=5,X=126,Y=46;
inline uint16_t ink(int x,int y){int g=40+(x+y)*150/(SIZE*SCALE*2);return uint16_t(0xf800|((g*63/255)<<5));}
inline bool finder(int x,int y){return (x<8&&y<8)||(x>=SIZE-8&&y<8)||(x<8&&y>=SIZE-8);}
inline int coverage(QRCode& qr,int col,int row,int x,int y){
 if(!qrcode_getModule(&qr,col,row))return 0;
 bool l=col&&qrcode_getModule(&qr,col-1,row),rr=col+1<SIZE&&qrcode_getModule(&qr,col+1,row),u=row&&qrcode_getModule(&qr,col,row-1),d=row+1<SIZE&&qrcode_getModule(&qr,col,row+1);int count=0;
 for(int sy:{1,3})for(int sx:{1,3}){int px=x*4+sx-10,py=y*4+sy-10;bool on=px*px+py*py<=100||(l&&px<0)||(rr&&px>=0)||(u&&py<0)||(d&&py>=0);count+=on;}
 return count*255/4;
}
inline void render(WheelRaster::Surface s,QRCode& qr){
 using namespace WheelRaster;
                                                                            
 for(int row=0;row<SIZE;++row)for(int col=0;col<SIZE;++col){if(finder(col,row))continue;
  for(int y=0;y<SCALE;++y)for(int x=0;x<SCALE;++x){int xx=X+col*SCALE+x,yy=Y+row*SCALE+y;if(yy<s.y0||yy>=s.y0+s.rows)continue;int a=coverage(qr,col,row,x,y);s.put(xx,yy,mix(0xffff,ink(col*SCALE+x,row*SCALE+y),a));}}
 for(int i=0;i<3;++i){int cx=X+(i==1?SIZE-7:0)*SCALE+17,cy=Y+(i==2?SIZE-7:0)*SCALE+17;
  for(int y=-18;y<=18;++y)for(int x=-18;x<=18;++x){int radius=x*x+y*y;if(radius>306)continue;uint16_t c=radius<156&&radius>=56?0xffff:ink(cx-X+x,cy-Y+y);s.put(cx+x,cy+y,c);}}
 const int cx=X+SIZE*SCALE/2,cy=Y+SIZE*SCALE/2;
 for(int y=-27;y<=27;++y)for(int x=-27;x<=27;++x){int d=x*x+y*y;if(d<=27*27)s.put(cx+x,cy+y,d>25*25?0xffff:0xfbe0);}
 text(s,"STERN",cx,cy-10,10,46,0xffff);text(s,"SOLDER",cx,cy+1,10,49,0xffff);
}
}
