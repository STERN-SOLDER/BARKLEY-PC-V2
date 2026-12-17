"""Reproducible native assets from the owner's unchanged MP3 reference and actual Rev05 map."""
from pathlib import Path
from pack_rows import packed_image
from PIL import Image,ImageDraw,ImageFont
import numpy as np,json,hashlib
r=Path(__file__).resolve().parents[1]
def arr(typ,name,values):
 v=list(map(int,values));return f'const {typ} {name}[]={{\n'+'\n'.join(','.join(map(str,v[i:i+24]))+',' for i in range(0,len(v),24))+'\n};\n'
def rgb565(a):
 a=np.asarray(a,dtype=np.uint16);return ((a[:,:,0]>>3)<<11)|((a[:,:,1]>>2)<<5)|(a[:,:,2]>>3)
a=r/'assets/music_loading';ref=Image.open(a/'MP3.png').convert('RGB');im=ref.resize((320,240),Image.Resampling.LANCZOS)
                                                                        
mask=Image.new('L',ref.size);mask.paste(Image.open(a/'1.png').convert('RGBA').getchannel('A'),(1504,72));mask=mask.resize((320,240),Image.Resampling.LANCZOS)
(a/'native_reference.png').parent.mkdir(exist_ok=True);im.save(a/'native_reference.png')
(r/'include/music_assets.h').write_text('#pragma once\n#include "packed_rows.h"\nnamespace MusicAssets {extern const PackedRows::Image<uint16_t> reference;extern const uint8_t catFront[];}\n')
(r/'include/music_assets_data.h').write_text('#pragma once\n#include "music_assets.h"\nnamespace MusicAssets {\n'+packed_image('reference',rgb565(im).ravel())+arr('uint8_t','catFront',np.asarray(mask)[190:232].ravel())+'}\n')
(a/'provenance.json').write_text(json.dumps({'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in a.glob('*.png') if p.name!='native_reference.png'},'canvas':[320,240],'cat_transform_full_resolution':[1504,72,1696,2016],'static_layout':'MP3.png downsampled unchanged; only battery, percent and progress are dynamic'},indent=2)+'\n')
                                                                               
a=r/'assets/keyboard_guide';W,H=320,1370
im=Image.new('RGB',(W,H),'#080d10');d=ImageDraw.Draw(im)
f='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';fb='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
fonts={n:ImageFont.truetype(f,n) for n in [9,10,11,12]};bold={n:ImageFont.truetype(fb,n) for n in [10,12,14,18]}
gold='#ffcc00';cyan='#54d6e6';purple='#bc99ff';white='#e9eeea';grey='#98a5a0'
def text(x,y,s,c=white,n=10,b=False):d.text((x,y),s,font=(bold if b else fonts)[n],fill=c)
def lines(y,ls,c=white):
 for line in ls:text(9,y,line,c);y+=15
 return y
def box(x,y,w,h,label,sw,color,small=''):
 d.rounded_rectangle((x,y,x+w,y+h),radius=5,fill='#121d21',outline=color)
 text(x+4,y+3,'SW'+str(sw),grey,9);font=bold[12 if len(label)<5 else 10];bb=d.textbbox((0,0),label,font=font);d.text((x+(w-bb[2])/2,y+19),label,font=font,fill=white)
 if small:text(x+w-14,y+3,small,color,9)
rows=[[0,4,8,12,16,20],[1,5,9,13,17,22],[2,6,10,14,18,23]]
def matrix(y,labels,color,shifts=None):
 for row,items in enumerate(rows):
  for col,sw in enumerate(items):box(7+col*52,y+row*48,48,44,labels[sw],sw,color,(shifts or {}).get(sw,''))
 y+=149
 for i,(label,sw) in enumerate([('CTRL',3),('FN',7),('SPACE',15),('SHIFT',19),('ENTER',21)]):box(7+i*62,y,58,44,label,sw,color)
 return y+52
text(8,6,'STERN OS / KEYBOARD',gold,14,True)
y=lines(31,['Working Rev05 layout · Enter = SW21','Tap Fn (SW7): 1 → 2 → 3 → 1.','The layer stays active after releasing Fn.','The top-bar number shows the active layer.'])
y+=7;text(8,y,'1 / ABC — DEFAULT',gold,14,True);y+=25
labels={0:'Q',4:'W',8:'E',12:'R',16:'T',20:'BACK',1:'A',5:'S',9:'D',13:'F',17:'G',22:'H',2:'Z',6:'X',10:'C',14:'V',18:'B',23:'N'}
y=matrix(y,labels,gold)
y=lines(y,['In text: tap a letter for lowercase.','Hold Shift (SW19) for uppercase.','SW20: Backspace; Ctrl + SW20 → Y.','Menus: S/X up/down, Z/C left/right.','Q: back. A: terminal (layers 1 and 2).'])
y+=15;text(8,y,'2 / LETTERS + CONTROL',cyan,14,True);y+=25
labels={0:'ESC',4:'W',8:'U',12:'I',16:'O',20:'P',1:'TAB',5:'↑',9:'D',13:'J',17:'K',22:'L',2:'←',6:'↓',10:'→',14:'V',18:'B',23:'M'}
y=matrix(y,labels,cyan)
y=lines(y,['Tap Fn once from layer 1.','E → u, R → i, T → o, SW20 → p.','F → j, G → k, H → l, N → m.','Shift + letter → uppercase letter.','ESC: back. TAB: terminal/menu.'])
y+=15;text(8,y,'3 / 123 — NUMBERS + SYMBOLS',purple,14,True);y+=25
labels=dict(zip([0,4,8,12,16,20,1,5,9,13,17,22,2,6,10,14,18,23],['1','2','3','4','5','6','7','8','9','0','-','=','[',']',';',"'",',','.']))
shifts=dict(zip([0,4,8,12,16,20,1,5,9,13,17,22,2,6,10,14,18,23],['!','@','#','$','%','^','&','*','(',')','_','+','{','}',':','"','<','>']))
y=matrix(y,labels,purple,shifts)
y=lines(y,['Tap Fn again from layer 2.','Tap: type the large symbol.','Hold Shift: type the small purple symbol.','Tap Fn again to return to layer 1.'])
y+=15;text(8,y,'CONTROLS + EXAMPLES',gold,14,True);y+=25
y=lines(y,['In shell lists S (SW5) / X (SW6) scroll','in every layer, just like the encoder.','In text fields these keys type the','characters of the selected layer.','Enter (SW21) confirms in every layer.','Space = SW15, Ctrl = SW3, Shift = SW19.','Encoder: one detent moves one item;','in text it moves the cursor. No SW11 key.','Tap Fn to switch layers. Holding Fn','does not select another temporary layer.','Examples: layer 1, E → e, Shift+E → E.','Layer 2: E → u, Shift+E → U.','Layer 3: E → 3, Shift+E → #.'])
im=im.crop((0,0,320,y+12));im.save(a/'instruction.png')
indexed=im.quantize(colors=16,method=Image.Quantize.MEDIANCUT);pix=np.asarray(indexed,dtype=np.uint8).ravel();packed=(pix[::2]<<4)|pix[1::2];palette=np.array(indexed.getpalette()[:48],dtype=np.uint16).reshape(1,16,3)
(r/'include/keyboard_guide_data.h').write_text('#pragma once\n#include "packed_rows.h"\nnamespace KeyboardGuideAssets {\nconstexpr int HEIGHT='+str(im.height)+';\n'+arr('uint16_t','palette',rgb565(palette).ravel())+packed_image('pixels',packed,160,1)+'}\n')
print('Guide height',im.height,'packed',len(packed),'MP3 exact reference320x240 packed')
