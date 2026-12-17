/*
 * SPDX-FileCopyrightText: 2015-2021 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*-----------------------------------------------------------------------------/
/ TJpgDec - Tiny JPEG Decompressor R0.01b                     (C)ChaN, 2012
/-----------------------------------------------------------------------------/
/ The TJpgDec is a generic JPEG decompressor module for tiny embedded systems.
/ This is a free software that opened for education, research and commercial
/  developments under license policy of following terms.
/
/  Copyright (C) 2012, ChaN, all right reserved.
/
/ * The TJpgDec module is a free software and there is NO WARRANTY.
/ * No restriction on use. You can use, modify and redistribute it for
/   personal, non-profit or commercial products UNDER YOUR RESPONSIBILITY.
/ * Redistributions of source code must retain the above copyright notice.
/
/-----------------------------------------------------------------------------*/

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

                
typedef enum {
    JDR_OK = 0,                   
    JDR_INTR,                                          
    JDR_INP,                                                              
    JDR_MEM1,                                                  
    JDR_MEM2,                                            
    JDR_PAR,                            
    JDR_FMT1,                                                   
    JDR_FMT2,                                          
    JDR_FMT3                                        
} esp_rom_tjpgd_result_t;

                           
typedef struct {
    uint16_t left;                
    uint16_t right;                
    uint16_t top;                
    uint16_t bottom;                
} esp_rom_tjpgd_rect_t;

typedef struct JDEC_s esp_rom_tjpgd_dec_t;

   
                                                                            
                                                                             
                                                                                                                                       
                                                                              
  
                                                                                                                                                 
   
typedef uint32_t (*esp_rom_tjpgd_input_function_t)(esp_rom_tjpgd_dec_t *dec, uint8_t *buffer, uint32_t ndata);

   
                                                                                        
  
                                                                    
                                                                                                                                                                    
                                                                             
                                                                                                                                                        
                                                                                                                  
                                                                                        
  
                                                     
  
                                                                             
                                                      
                                                                                 
  
                                                                                     
                                                                                        
                                                                
   
typedef uint32_t (*esp_rom_tjpgd_output_function_t)(esp_rom_tjpgd_dec_t *dec, void *bitmap, esp_rom_tjpgd_rect_t *rect);

struct JDEC_s {
    uint32_t dctr;                                                                 
    uint8_t *dptr;                                         
    uint8_t *inbuf;                                          
    uint8_t dmsk;                                                         
    uint8_t scale;                                        
    uint8_t msx, msy;                                                          
    uint8_t qtid[3];                                                         
    int16_t dcv[3];                                                        
    uint16_t nrst;                                    
    uint32_t width, height;                                          
    uint8_t *huffbits[2][2];                                                    
    uint16_t *huffcode[2][2];                                            
    uint8_t *huffdata[2][2];                                                
    int32_t *qttbl[4];                                       
    void *workbuf;                                                          
    uint8_t *mcubuf;                                            
    void *pool;                                                       
    uint32_t sz_pool;                                                      
    esp_rom_tjpgd_input_function_t infunc;                                            
    void *device;                                                                      
};

                           

   
                                                                                                        
                                                                                                                                          
                                                                
                                                                                                                                        
                                                                  
                                                                                                                           
                                                                           
                                                                                       
                                                                                                                                                 
                                                                                                                         
  
          
                                                                      
                                                                                                    
                                                              
                                                                                            
                                                                          
                                                                     
                                                                            
                                                                                
   
esp_rom_tjpgd_result_t esp_rom_tjpgd_prepare(esp_rom_tjpgd_dec_t *dec, esp_rom_tjpgd_input_function_t infunc, void *work, uint32_t sz_work, void *dev);

   
                                                              
                                                      
                                                                                                                                                                           
                                                                                                              
  
          
                                    
                                                                               
                                                                                                   
                                                                 
                                                                     
   
esp_rom_tjpgd_result_t esp_rom_tjpgd_decomp(esp_rom_tjpgd_dec_t *dec, esp_rom_tjpgd_output_function_t outfunc, uint8_t scale);

#ifdef __cplusplus
}
#endif
