"""Reproduce theme-coloured firmware/SVG masks from the owner's PNG (Pillow).
The generated header is committed: firmware builds do not need Pillow.
"""
from pathlib import Path
from PIL import Image
import hashlib,re
root=Path(__file__).resolve().parents[1];source=root/'assets/stern_os_logo_reference_v2.png'
                                                                                 
                                                                                 
im=Image.open(source).convert('L');sourceMask=im.point(lambda v:255 if v>=128 else 0)
bbox=sourceMask.getbbox();assert bbox==(27,21,406,92)
im=sourceMask.crop(bbox);sw,sh=im.size;mask=Image.new('1',(200,38))
for y in range(38):
 for x in range(200):
  region=im.crop((x*sw//200,y*sh//38,((x+1)*sw+199)//200,((y+1)*sh+37)//38))
  if region.getbbox():mask.putpixel((x,y),1)
raw=mask.tobytes();assert len(raw)==950
header='#pragma once\n#include <Arduino.h>\n// Derived from owner-supplied reference v2; original SHA256 '+hashlib.sha256(source.read_bytes()).hexdigest()+'\nnamespace SternLogo {\nconstexpr int W=200,H=38;\nconst uint8_t mask[] PROGMEM={\n'
header+='\n'.join(','.join(map(str,raw[i:i+25]))+',' for i in range(0,len(raw),25))+'\n};\ninline bool pixel(int x,int y){return x>=0&&x<W&&y>=0&&y<H&&(pgm_read_byte(mask+y*((W+7)/8)+x/8)&(0x80>>(x%8)));}\n}\n'
(root/'include/stern_logo.h').write_text(header)
paths=[]
for y in range(38):
 x=0
 while x<200:
  if not mask.getpixel((x,y)):x+=1;continue
  start=x
  while x<200 and mask.getpixel((x,y)):x+=1
  n=x-start;paths.append(f'M{start} {y}h{n}v1h-{n}z')
svg='<svg class="stern-logo" viewBox="0 0 200 38" role="img" aria-label="STERN OS"><title>STERN OS</title><path fill="currentColor" d="'+''.join(paths)+'"/></svg>'
p=root/'web/index.html';s=p.read_text();s,n=re.subn(r'<svg class="stern-logo".*?</svg>',lambda _:svg,s,count=1);assert n==1;p.write_text(s)
