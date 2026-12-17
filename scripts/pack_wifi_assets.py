from pathlib import Path
from pack_rows import packed_image
from PIL import Image,ImageDraw,ImageFont
import numpy as np,json,hashlib
r=Path(__file__).resolve().parents[1]
def arr(t,n,v):
 v=list(map(int,np.asarray(v).ravel()));return 'const '+t+' '+n+'[]={\n'+'\n'.join(','.join(map(str,v[i:i+24]))+',' for i in range(0,len(v),24))+'\n};\n'
def rgb565(a):
 a=np.asarray(a,dtype=np.uint16);return ((a[:,:,0]>>3)<<11)|((a[:,:,1]>>2)<<5)|(a[:,:,2]>>3)
a=r/'assets/wifi_transfer1';qr=Image.open(a/'0.png').convert('RGB').resize((320,240),Image.Resampling.LANCZOS)
qrPixels=np.asarray(qr).copy();region=qrPixels[28:236,103:320];ink=(region[:,:,0]>40)&(region[:,:,2]<245);region[ink]=255;qr=Image.fromarray(qrPixels)
a=r/'assets/wifi_transfer2';ref=Image.open(a/'0.png').convert('RGB').resize((320,240),Image.Resampling.LANCZOS)
                                                                              
                                                                               
glow=Image.open(a/'2.png').convert('RGBA').resize((312,104),Image.Resampling.LANCZOS)
g=np.zeros((240,320,4),float);g[136:240,:312]=np.asarray(glow,dtype=float)
a0=g[:,:,3:4]/255;rgb=np.asarray(ref,dtype=float);base=np.clip((rgb-g[:,:,:3]*a0)/np.maximum(.01,1-a0),0,255)
                                                                             
clean=Image.new('RGBA',(3200,2400),(0,0,0,255));clean.alpha_composite(Image.open(a/'1.png').convert('RGBA'),(649,284));clean=np.asarray(clean.convert('RGB').resize((320,240),Image.Resampling.LANCZOS),dtype=float)
base[178:240,:105]=clean[178:240,:105];base[219:240,213:320]=clean[219:240,213:320]
                                                                      
beam=np.zeros((240,320),np.uint8)
source=np.asarray(ref)
for y in range(158,240):
 for x in range(148,173):
  rr,gg,bb=map(int,source[y,x]);
  if (bb>rr*.6 and rr>20) or (gg>rr*1.5 and x>=150 and x<=169):
                                                                     
   left=150 if y>=168 else 150+(168-y)//2;right=170 if y>=168 else 170-(168-y)//2
   if left<=x<right:beam[y,x]=255
                                                                                 
base[beam>0]=0
out='#pragma once\n#include "wifi_assets.h"\nnamespace WiFiAssets {\n'
out+=packed_image('qrReference',rgb565(qr).ravel());out+=packed_image('connectedBase',rgb565(base).ravel())
out+=arr('uint8_t','glow',np.rint(a0[:,:,0]*255).astype(np.uint8)[136:]);out+=arr('uint8_t','beam',beam[156:])
                                                                                 
                                                                                       
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',10)
glyphs=[]
for code in range(32,127):
 glyph=Image.new('L',(7,12));ImageDraw.Draw(glyph).text((0,-1),chr(code),font=font,fill=255);glyphs.extend(np.asarray(glyph).ravel())
out+=arr('uint8_t','passwordFont',glyphs);out+='}\n'
(r/'include/wifi_assets.h').write_text('#pragma once\n#include "packed_rows.h"\nnamespace WiFiAssets {extern const PackedRows::Image<uint16_t> qrReference,connectedBase;extern const uint8_t glow[],beam[],passwordFont[];}\n')
(r/'include/wifi_assets_data.h').write_text(out)
for i in [1,2]:
 a=r/'assets'/('wifi_transfer'+str(i));(a/'provenance.json').write_text(json.dumps({'native_canvas':[320,240],'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in a.glob('*.png')},'layout':'unchanged reference downsampled; real QR/session/battery and transfer state are dynamic'},indent=2)+'\n')
print('Packed Wi-Fi reference layouts, supplied glow alpha and mouth stream')
