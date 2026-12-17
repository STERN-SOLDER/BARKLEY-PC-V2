"""Pack the pinned offline converter into the existing unused data partition."""
from pathlib import Path
import gzip,hashlib,json,struct

NAMES=('ffmpeg.js','814.ffmpeg.js','ffmpeg-core.js','ffmpeg-core.wasm')
ADDRESS=0x810000
CAPACITY=0x17e0000

def pack(root):
    root=Path(root)
    source=root/'SD_CARD_S3/web/converter'
    payload=bytearray(4096)
    struct.pack_into('<8sII',payload,0,b'BPCVCON1',1,len(NAMES))
    report={}
    for i,name in enumerate(NAMES):
        original=(source/name).read_bytes()
        data=gzip.compress(original,compresslevel=9,mtime=0)
        offset=len(payload)
        struct.pack_into('<24sIII32s',payload,16+68*i,name.encode('ascii'),offset,len(data),len(original),hashlib.sha256(data).digest())
        payload.extend(data)
        report[name]={'offset':offset,'gzip_bytes':len(data),'original_bytes':len(original),'sha256':hashlib.sha256(original).hexdigest()}
    assert len(payload)<=CAPACITY
    target=root/'USB_FIRMWARE/converter_assets.bin'
    if not target.exists() or target.read_bytes()!=payload:target.write_bytes(payload)
    (target.with_suffix('.json')).write_text(json.dumps({'address':hex(ADDRESS),'bytes':len(payload),'sha256':hashlib.sha256(payload).hexdigest(),'assets':report},indent=2)+'\n',encoding='utf-8')
    return target

if __name__=='__main__':
    print(pack(Path(__file__).resolve().parents[1]))
