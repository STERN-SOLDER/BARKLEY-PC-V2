"""Pack the owner video-loading reference unchanged; cat overlays the dynamic bar."""
from pathlib import Path
from pack_rows import packed_image
from PIL import Image
import numpy as np,hashlib,json,shutil
from scipy.ndimage import binary_fill_holes
r=Path(__file__).resolve().parents[1];a=r/'assets/video_loading';a.mkdir(parents=True,exist_ok=True)
ref=Image.open(a/'1.png').convert('RGB');im=ref.resize((320,240),Image.Resampling.LANCZOS);im.save(a/'native_reference.png')
cat=Image.open(a/'3.png').convert('RGBA');alpha=np.asarray(cat.getchannel('A'));filled=binary_fill_holes(alpha>30);alpha=np.maximum(alpha,filled.astype(np.uint8)*255);mask=Image.new('L',ref.size);mask.paste(Image.fromarray(alpha),(1512,194));mask=mask.resize((320,240),Image.Resampling.LANCZOS)
def arr(t,n,v):
 v=list(map(int,v));return 'const '+t+' '+n+'[]={\n'+'\n'.join(','.join(map(str,v[i:i+24]))+',' for i in range(0,len(v),24))+'\n};\n'
rgb=np.asarray(im,dtype=np.uint16);rgb=((rgb[:,:,0]>>3)<<11)|((rgb[:,:,1]>>2)<<5)|(rgb[:,:,2]>>3)
(r/'include/video_launch_assets.h').write_text('#pragma once\n#include "packed_rows.h"\nnamespace VideoLaunchAssets {extern const PackedRows::Image<uint16_t> reference;extern const uint8_t catFront[];}\n')
(r/'include/video_launch_assets_data.h').write_text('#pragma once\n#include "video_launch_assets.h"\nnamespace VideoLaunchAssets {\n'+packed_image('reference',rgb.ravel())+arr('uint8_t','catFront',np.asarray(mask)[190:232].ravel())+'}\n')
(a/'provenance.json').write_text(json.dumps({'sources':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in a.glob('[123].png')},'cat_transform_full_resolution':[1512,194,1673,1981],'canvas':[320,240],'layout':'unchanged1.png scaled with Lanczos; dynamic battery,percent,bar only'},indent=2)+'\n')
