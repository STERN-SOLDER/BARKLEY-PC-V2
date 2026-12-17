"""Check actual Xtensa ENTRY frames: host tests have a much larger stack than ESP32."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
Import('env')

def check(source,target,env):
 path=Path(str(target[0]))
 with path.open('rb') as f:
  elf=ELFFile(f);symbols=elf.get_section_by_name('.symtab');frames={}
  limits={'_ZN9AppLoader6launchE':1536,'_ZN6SDApps7inspectE':768,'_ZN11ImageStream6verifyI':1024}
  for prefix,limit in limits.items():
   matches=[s for s in symbols.iter_symbols() if s.name.startswith(prefix) and s['st_size'] and isinstance(s['st_shndx'],int)]
   if len(matches)!=1:raise RuntimeError('Cannot locate unique launch-stack symbol: '+prefix)
   symbol=matches[0];section=elf.get_section(symbol['st_shndx']);offset=symbol['st_value']-section['sh_addr'];code=section.data()[offset:offset+3];instruction=int.from_bytes(code,'little')
   if instruction&0xfff!=0x136:raise RuntimeError('Expected Xtensa windowed ENTRY: '+symbol.name)
   size=(instruction>>12)*8
   if size>limit:raise RuntimeError('Unsafe launch stack frame: %s uses%d bytes (limit%d)'%(symbol.name,size,limit))
   frames[prefix]=size
  total=sum(frames.values())
  if total>3328:raise RuntimeError('Nested loader frames exceed3328 bytes')
  print('Loader stack guard: actual Xtensa frames %s; nested%d bytes,12KiB loop stack PASS'%(frames,total))
env.Depends('$BUILD_DIR/${PROGNAME}.elf','$PROJECT_DIR/scripts/loader_stack_guard.py')
env.AddPostAction('$BUILD_DIR/${PROGNAME}.elf',env.VerboseAction(check,'Checking actual Xtensa loader stack frames'))
