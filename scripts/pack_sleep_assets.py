"""Pack the exact owner layout; dynamic bar is composited below the owner cat."""
from pathlib import Path
from pack_rows import packed_image
from PIL import Image
import numpy as np,hashlib,json
r=Path(__file__).resolve().parents[1];a=r/'assets/deep_sleep'
im=Image.open(a/'reference.png').convert('RGB').resize((320,240),Image.Resampling.LANCZOS)
rgb=np.asarray(im,dtype=np.uint16);pixels=((rgb[:,:,0]>>3)<<11)|((rgb[:,:,1]>>2)<<5)|(rgb[:,:,2]>>3)
cat=Image.open(a/'cat.png').convert('RGBA').resize((187,196),Image.Resampling.LANCZOS)
mask=Image.new('L',(320,240));mask.paste(cat.getchannel('A'),(123,38))
def arr(ctype,name,values):
 values=list(map(int,values));return f'const {ctype} {name}[]={{\n'+ '\n'.join(','.join(map(str,values[i:i+24]))+',' for i in range(0,len(values),24))+'\n};\n'
text='#pragma once\n#include "sleep_assets.h"\nnamespace SleepAssets {\n'
text+=packed_image('reference',pixels.ravel())
text+=arr('uint8_t','catFront',np.asarray(mask)[174:240].ravel())
text+='}\n'
(r/'include/sleep_assets_data.h').write_text(text)
(r/'include/sleep_assets.h').write_text('#pragma once\n#include "packed_rows.h"\nnamespace SleepAssets {extern const PackedRows::Image<uint16_t> reference;extern const uint8_t catFront[];}\n')
(a/'provenance.json').write_text(json.dumps({'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in a.glob('*.png')},'canvas':[320,240],'cat_transform':[123,38,187,196],'dynamic_regions':{'bar':[0,188,320,228],'percent':[86,174,123,188],'battery':[263,1,320,24]},'static_layout':'exact reference resized with Lanczos; no rearrangement'},indent=2)+'\n')
print('Packed exact 320x240 reference and foreground cat mask; all supplied PNGs retained')
