from pathlib import Path
import importlib.util,contextlib,io
r=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('stern_pc_link',r/'tools/pc_link.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
class Connection:
 def __init__(self,**kw):self.is_open=False;self.dtr=True;self.rts=True;self.port=None;self.written=[];self.reply=b'STERN_PC_ACK\r\nSTERN_TIME_OK 1796006400000 60 Europe/Zurich\r\n'
 def open(self):assert not self.dtr and not self.rts and self.port=='COM7';self.is_open=True
 def write(self,bytes):self.written.append(bytes);return len(bytes)
 def read(self,n):reply=self.reply;self.reply=b'';return reply
 def flush(self):pass
 def close(self):self.is_open=False
created=[]
def factory(**kw):c=Connection(**kw);created.append(c);return c
m.serial.Serial=factory
with contextlib.redirect_stdout(io.StringIO()):assert m.run('COM7',True,'Europe/Zurich')==0
assert not created[0].is_open and created[0].written[0]==b'pc ping\n' and created[0].written[1].startswith(b'time sync ') and created[0].written[-1]==b'pc bye\n'
assert b'Europe/Zurich\n' in created[0].written[1]
try:m.clock_command('UTC;reboot');raise AssertionError('invalid zone accepted')
except ValueError:pass
print('PASS actual PC companion: selected port only, DTR/RTS disabled before open, clock + heartbeat, acknowledgement required, clean close and invalid-zone rejection')
