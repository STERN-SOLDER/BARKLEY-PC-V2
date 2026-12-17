"""Reproducible font and owner-art masks for the 320x240 wheel UI (no runtime blur)."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import math,json,hashlib
r=Path(__file__).resolve().parents[1];a=r/'assets/wheel_menu';font=ImageFont.truetype(str(a/'STERN_Display_Heavy.ttf'),64)
FONT_H=74;FONT_SCALE_H=52;BASELINE=60
chars=list(range(32,127))+list(range(0x410,0x450))+[0x401,0x451]
data=[];glyphs=[]
for code in chars:
 c=chr(code);w=max(1,math.ceil(font.getlength(c)));im=Image.new('L',(w,FONT_H));box=font.getbbox(c,anchor='ls');assert box[0]>=0 and box[2]<=w and BASELINE+box[1]>=0 and BASELINE+box[3]<=FONT_H,(c,box,w);ImageDraw.Draw(im).text((0,BASELINE),c,font=font,fill=255,anchor='ls')
 pixels=[(v+8)//17 for v in im.getdata()];off=len(data)
 for i in range(0,len(pixels),2):data.append((pixels[i]<<4)|(pixels[i+1] if i+1<len(pixels) else 0))
 glyphs.append((code,w,off))
                                                               
im=Image.open(a/'rail_reference.png').convert('RGBA');crop=im.crop((215,1150,440,1220));rgb=crop.convert('RGB');mask=rgb.convert('L');box=mask.point(lambda v:255 if v>45 else 0).getbbox();mask=mask.crop(box).resize((21,6),Image.Resampling.LANCZOS)
mask=mask.point(lambda v:min(255,v*255//max(1,mask.getextrema()[1])))
rail=[]
for blur in (0,.6,1.2,2.0):
 tile=Image.new('L',(29,14));tile.paste(mask,(4,4));tile=tile.filter(ImageFilter.GaussianBlur(blur));rail.extend(tile.getdata())
logo=Image.open(a/'logo_reference.png').convert('RGBA');ink=Image.new('L',logo.size);ink.putdata([p[3]*(255-max(p[:3]))//255 for p in logo.getdata()]);ink=ink.resize((63,14),Image.Resampling.LANCZOS)
def arr(name,values,typ='uint8_t'):
 return f'const {typ} {name}[]={{\n'+''.join(','.join(str(v) for v in values[i:i+32])+',\n' for i in range(0,len(values),32))+'};\n'
out='#pragma once\n#include <stdint.h>\nnamespace WheelAssets {\nstruct Glyph{uint16_t code,width;uint32_t offset;};\ninline constexpr int FONT_H=74,FONT_SCALE_H=52,RAIL_W=29,RAIL_H=14;\n'
out+='const Glyph glyphs[]={'+','.join('{%d,%d,%d}'%g for g in glyphs)+'};\n'+arr('font',data)+arr('rail',rail)+arr('logo',list(ink.getdata()))+'}\n'
(r/'include/wheel_assets_data.h').write_text(out.replace('inline constexpr int','constexpr int').replace('struct Glyph{uint16_t code,width;uint32_t offset;};','').replace('constexpr int FONT_H=74,FONT_SCALE_H=52,RAIL_W=29,RAIL_H=14;','').replace('#include <stdint.h>','#include \"wheel_assets.h\"'))
(r/'include/wheel_assets.h').write_text('#pragma once\n#include <stdint.h>\nnamespace WheelAssets {struct Glyph{uint16_t code,width;uint32_t offset;};constexpr int FONT_H=74,FONT_SCALE_H=52,RAIL_W=29,RAIL_H=14;extern const Glyph glyphs[];extern const uint8_t font[],rail[],logo[];}\n')
(a/'provenance.json').write_text(json.dumps({'font':font.getname(),'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in a.iterdir() if p.suffix in ['.ttf','.png']},'glyphs':len(glyphs),'font_bytes':len(data),'font_height':FONT_H,'logical_height':FONT_SCALE_H,'baseline':BASELINE,'rail_source_box':[215,1150,440,1220]},indent=2))
print('Wheel assets:',len(data),'font bytes,',len(glyphs),'glyphs; source capsule + preblurred edge masks')
