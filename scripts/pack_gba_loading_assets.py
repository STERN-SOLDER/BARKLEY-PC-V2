"""Pack the owner's gamepad and precompute loading masks/palette; no runtime PNG."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import colorsys, hashlib, json
root=Path(__file__).resolve().parents[1]
assets=root/'assets/gba_loading'
pad=Image.open(assets/'gamepad.png').convert('RGBA').resize((27,18),Image.Resampling.LANCZOS)
logo=Image.open(root/'assets/wheel_menu/logo_reference.png').convert('RGBA')
ink=Image.new('L',logo.size);ink.putdata([p[3]*(255-max(p[:3]))//255 for p in logo.getdata()]);ink=ink.resize((95,21),Image.Resampling.LANCZOS)
mask=Image.new('L',(9*8,32*8));ImageDraw.Draw(mask).rounded_rectangle((0,0,9*8-1,32*8-1),radius=9*4,fill=255)
mask=mask.resize((9,32),Image.Resampling.LANCZOS).filter(ImageFilter.GaussianBlur(.25))
def rgb565(rgb):
 r,g,b=rgb;return (r>>3)<<11|(g>>2)<<5|(b>>3)
def array(ctype,name,values):
 return 'static const '+ctype+' '+name+'[] = {\n'+ '\n'.join(','.join(map(str,values[i:i+24]))+',' for i in range(0,len(values),24))+'\n};\n'
text='#pragma once\n#include <stdint.h>\nnamespace GBALoadAssets {\n'
text+=array('uint16_t','gamepad',[rgb565(c[:3]) for c in pad.getdata()])
text+=array('uint8_t','gamepadAlpha',[c[3] for c in pad.getdata()])
text+=array('uint8_t','logoInk',list(ink.getdata()))
text+=array('uint8_t','capsule',list(mask.getdata()))
text+=array('uint16_t','rainbow',[rgb565(tuple(round(c*255) for c in colorsys.hsv_to_rgb(i/64, .92, 1))) for i in range(64)])
text+='}\n'
(root/'include/gba_loading_assets.h').write_text(text)
(assets/'provenance.json').write_text(json.dumps({p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in assets.iterdir() if p.suffix in {'.png','.jpg'}},indent=2)+'\n')
print('Packed owner gamepad, 9x32 capsule alpha and 64-color rainbow palette')
