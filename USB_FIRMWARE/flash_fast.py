"""Installed esptool4, one connection, real MD5 skipping of fixed converter data.
All firmware chip/security/write/verification checks remain esptool's own.
"""
import hashlib
import importlib.util
from pathlib import Path
import sys
ADDRESS=0x810000
CAPACITY=0x17e0000

def select_images(esp,args):
    images=list(args.addr_filename)
    if (getattr(args,'erase_all',False) or getattr(args,'encrypt',False)
            or getattr(args,'encrypt_files',None) or getattr(esp,'secure_download_mode',False)
            or esp.CHIP_NAME!='ESP32-S3'):
        return images
    result=[]
    for address,stream in images:
        if address!=ADDRESS:
            result.append((address,stream));continue
        position=stream.tell()
        try:
            stream.seek(0);data=stream.read()
        finally:
            stream.seek(position)
        if len(data)<4096 or len(data)>CAPACITY or data[:8]!=b'BPCVCON1':
            raise ValueError('Invalid converter data image; shell/SD files were not changed.')
                                                                                
                                                                       
        try:
            actual=esp.flash_md5sum(address,len(data))
            if isinstance(actual,bytes):actual=actual.decode('ascii')
        except Exception as error:
            print('Converter check unavailable; writing supplied image: '+str(error))
            result.append((address,stream));continue
        if actual.lower()==hashlib.md5(data).hexdigest():
            print('Converter already verified on this device: skipping %d bytes.'%len(data))
        else:
            print('Installing converter data once (%d bytes).'%len(data))
            result.append((address,stream))
    return result

def load_esptool(original):
    """Load the selected SDK package with a local offline dependency fallback."""
    sys.path.insert(0,str(Path(original).resolve().parent))
    if importlib.util.find_spec('intelhex') is None:
        wheel=Path(__file__).resolve().parent/'python_deps/intelhex-2.3.0-py2.py3-none-any.whl'
        expected='87cc5225657524ec6361354be928adfd56bcf2a3dcc646c40f8f094c39c07db4'
        if not wheel.is_file():
            raise SystemExit('Missing bundled intelhex. Extract the complete USB upload fix into the project root, including USB_FIRMWARE/python_deps.')
        if hashlib.sha256(wheel.read_bytes()).hexdigest()!=expected:
            raise SystemExit('Bundled intelhex checksum failed. Extract the USB upload fix again.')
                                                                            
                                                                                 
        sys.path.insert(1,str(wheel))
    import esptool
    return esptool

def main(argv=None):
    argv=list(sys.argv[1:] if argv is None else argv)
    if len(argv)<2 or argv[0]!='--bpc-esptool':
        raise SystemExit('Use --bpc-esptool PATH followed by the normal esptool arguments.')
    esptool=load_esptool(argv[1])
    if not str(esptool.__version__).startswith('4.'):
        raise SystemExit('This project requires its pinned esptool4 package.')
    original_write=esptool.write_flash
    def write_flash(esp,args):
        previous=args.addr_filename
        try:
            args.addr_filename=select_images(esp,args)
            return original_write(esp,args)
        finally:
            args.addr_filename=previous
    esptool.write_flash=write_flash
    try:
        esptool.main(argv[2:])
    except esptool.FatalError as error:
        raise SystemExit('Flash failed: '+str(error))

if __name__=='__main__':main()
