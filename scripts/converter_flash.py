"""Optional prebuilt converter; skip unchanged device data on USB upload.
No SD_CARD_S3 reads or compression during normal Build.
"""
from pathlib import Path
Import('env')
if env.get('PIOENV') in ('barkley_s3','barkley_s3_release'):
    root=Path(env.subst('$PROJECT_DIR'))
                                                                               
                                                                          
    wheel=root/'USB_FIRMWARE/python_deps/intelhex-2.3.0-py2.py3-none-any.whl'
    if wheel.is_file():env.PrependENVPath('PYTHONPATH',str(wheel))
    image=root/'USB_FIRMWARE/converter_assets.bin'
    if image.is_file():
        env.Append(FLASH_EXTRA_IMAGES=[('0x810000',str(image))])
                                                                                
        env.Append(UPLOADERFLAGS=['0x810000','"'+image.as_posix()+'"'])
        original=env.subst('$UPLOADER')
        env.Prepend(UPLOADERFLAGS=['--bpc-esptool','"'+Path(original).as_posix()+'"'])
        env.Replace(UPLOADER=str(root/'USB_FIRMWARE/flash_fast.py'))
    else:
        print('Converter image absent: shell build/upload remains available. Existing device converter data is retained.')
