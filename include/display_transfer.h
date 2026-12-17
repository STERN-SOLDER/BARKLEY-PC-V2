#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "system_ui.h"
#if CONFIG_IDF_TARGET_ESP32S3
#include "s3_board.h"
#endif
namespace DisplayTransfer {
inline void push(TFT_eSprite& sprite,int x,int y,int sx,int sy,int w,int h){
#if CONFIG_IDF_TARGET_ESP32S3
    if((y<236&&y+h>228&&x<313&&x+w>253)||SystemUI::animationActive()||(y<19&&y+h>3&&x<320&&x+w>0))SystemUI::invalidate();
                                                                                            
    for(int row=0;row<h;row+=8){
        S3Board::pollEncoder();
        const int rows=h-row<8?h-row:8;
        sprite.pushSprite(x,y+row,sx,sy+row,w,rows);
    }
    S3Board::pollEncoder();
#else
    sprite.pushSprite(x,y,sx,sy,w,h);
#endif
}
}
