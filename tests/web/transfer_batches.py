"""Real browser exercises the shipped JS, multipart transport and streamed stages."""
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from playwright.sync_api import sync_playwright
import tempfile,threading,time,json,hashlib,email,email.policy,urllib.parse,os
from PIL import Image
r=Path(__file__).resolve().parents[2]
html=(r/'web/index.html').read_text().replace('__BPC_CHIP_ID__','9').replace('__BPC_APP_MAX__','4194304').replace('/*__BPC_VIDEO_CONVERTER__*/',(r/'web/video_converter.js').read_text()).encode()
received=[];committed=[];mode='normal';stage=0
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def send_json(self,data,code=200):
  body=json.dumps(data).encode();self.send_response(code);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
 def do_GET(self):
  path=urllib.parse.urlparse(self.path).path
  if path=='/':
   self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.send_header('Content-Length',str(len(html)));self.end_headers();self.wfile.write(html);return
  if path=='/api/status':return self.send_json(dict(ok=True,token='batch-token',sd=True,storage=True,chipId=9,appMaxSize=4194304,clock='12:00',version='0.8.16-s3',network='Connected'))
  if path=='/api/preferences':return self.send_json(dict(ok=True,themes=[dict(id=0,name='Gold',color=65024)],ledEffects=['Cyan'],theme=0,revision=1,effectsEnabled=1,effectsVolume=35,mediaVolume=50))
  if path=='/api/keyboard':return self.send_json(dict(ok=True,mode='gpio',active='gpio',automatic=False,ready=True))
  return self.send_json(dict(ok=True,files=[],path='/',date='30.11.2026'))
 def do_POST(self):
  global stage
  body=self.rfile.read(int(self.headers.get('Content-Length',0)))
  if not self.path.startswith('/api/upload'):return self.send_json(dict(ok=True))
  assert self.headers['X-BPC-Token']=='batch-token' and self.headers['X-BPC-Progress']=='1'
  part=list(email.message_from_bytes(('Content-Type: '+self.headers['Content-Type']+'\r\nMIME-Version:1.0\r\n\r\n').encode()+body,policy=email.policy.default).iter_parts())[0]
  data=part.get_payload(decode=True);query=urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query);name=query.get('name',query.get('path'))[0]
  assert len(data)==int(self.headers['X-File-Size']) and hashlib.sha256(data).hexdigest()==self.headers['X-Content-SHA256']
  received.append((name,data));current_mode=mode;stage=90
  self.send_response(200);self.send_header('Content-Type','application/x-ndjson');self.send_header('Cache-Control','no-store');self.end_headers()
  try:
   for percent in [90,93,96,99]:
    stage=percent;self.wfile.write((json.dumps(dict(percent=percent,stage='Verifying and saving on microSD'))+'\n').encode());self.wfile.flush();time.sleep(.12 if current_mode!='cancel' else .45)
   if current_mode=='fail':item=dict(percent=99,stage='Transfer failed',ok=False,message='SD commit failed (injected)')
   else:committed.append(name);item=dict(percent=100,stage='Saved to microSD',ok=True,message='Saved to '+name)
   self.wfile.write((json.dumps(item)+'\n').encode());self.wfile.flush()
  except (BrokenPipeError,ConnectionResetError):pass
server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start()
with tempfile.TemporaryDirectory(prefix='stern-batches-') as work:
 work=Path(work);photos=[]
 for i in range(6):
  path=work/f'photo_{i}.png';Image.new('RGB',(640,360),(255,0,i*30)).save(path);photos.append(str(path))
 with sync_playwright() as p:
  browser=p.chromium.launch(headless=True,executable_path=os.environ['STERN_TEST_CHROMIUM'],args=['--no-sandbox','--no-zygote','--disable-dev-shm-usage','--disable-gpu','--no-proxy-server'])
  page=browser.new_page(viewport=dict(width=320,height=844));errors=[];page.on('pageerror',lambda e:errors.append(str(e)));page.goto(f'http://127.0.0.1:{server.server_port}/');page.wait_for_function('deviceReady')
  page.evaluate('''window.samples=[];window.actualProgress=transferProgress;transferProgress=function(...args){const result=actualProgress(...args);samples.push({prefix:args[0],percent:args[2],committed:!!args[3],display:document.getElementById(args[0]+'Progress').value,text:document.getElementById(args[0]+'Status').innerText});return result;};undefined;''')
  page.set_input_files('#photo',photos);page.wait_for_function("document.getElementById('photoStatus').textContent.includes('1 to 5')");assert page.is_disabled('#sendPhoto')
  page.set_input_files('#photo',photos[:5]);page.wait_for_function('photoQueue.length===5');page.click('#sendPhoto');page.wait_for_function("document.getElementById('photoProgress').value>=93 && document.getElementById('photoProgress').value<100")
  assert 'Verifying' in page.inner_text('#photoStatus') and page.locator('#photoStatus .transfer-percent').count()==1
  box=page.locator('#photoStatus').bounding_box();percent=page.locator('#photoStatus .transfer-percent').bounding_box();assert percent['x']+percent['width']<=box['x']+box['width']
  page.wait_for_function("!busy && document.getElementById('photoStatus').textContent.includes('All 5')",timeout=30000)
  assert len(received)==5 and len(committed)==5
  for name,data in received:
   assert len(data)==153600 and name.endswith('.raw') and data[:640]==bytes(640)                              
  assert 'Overall 100%' in page.inner_text('#photoStatus')
  page.click('#tab-apps');files=[str(r/'SD_CARD_S3/apps'/name) for name in ['images.bin','mp3_player.bin','video_player.bin']]
  page.set_input_files('#appFile',files);page.wait_for_function('appInfo.length===3');page.click('#sendApp');page.wait_for_function("!busy && document.getElementById('appStatus').textContent.includes('All 3')",timeout=30000)
  assert [name for name,_ in received[5:]]==['images.bin','mp3_player.bin','video_player.bin']
  page.set_input_files('#appFile',[dict(name='images.bin',mimeType='application/octet-stream',buffer=Path(files[0]).read_bytes()),dict(name='same.bin',mimeType='application/octet-stream',buffer=Path(files[0]).read_bytes())]);page.wait_for_function("document.getElementById('appStatus').textContent.includes('same application')");assert page.is_disabled('#sendApp')
  page.click('#tab-photos');page.set_input_files('#photo',photos[:2]);page.wait_for_function('photoQueue.length===2');mode='cancel';prior=len(received);page.click('#sendPhoto');page.wait_for_function("document.getElementById('photoProgress').value>=93");page.click('#cancelPhoto');page.wait_for_function('!busy');time.sleep(1.5);assert len(received)==prior+1 and 'cancelled' in page.inner_text('#photoStatus');assert page.evaluate("document.getElementById('photoProgress').value<100")
  mode='fail';page.set_input_files('#photo',photos[:1]);page.wait_for_function('photoQueue.length===1');page.click('#sendPhoto');page.wait_for_function("!busy && document.getElementById('photoStatus').textContent.includes('SD commit failed')");assert page.evaluate("document.getElementById('photoProgress').value<100")
  mode='normal';page.click('#tab-music');page.set_input_files('#musicFile',[str(r/'assets/sounds/8bit.mp3'),str(r/'assets/sounds/enc.mp3')]);page.wait_for_function('musicInfo.length===2');page.click('#sendMusic');page.wait_for_function("!busy && document.getElementById('musicStatus').textContent.includes('All 2')",timeout=30000)
  page.click('#tab-files');page.set_input_files('#anyFiles',[dict(name='first.txt',mimeType='text/plain',buffer=b'first'),dict(name='second.txt',mimeType='text/plain',buffer=b'second')]);page.click('#sendFiles');page.wait_for_function("!busy && document.getElementById('filesStatus').textContent.includes('Files verified')",timeout=30000)
  assert received[-2][0]=='/first.txt' and received[-1][0]=='/second.txt'
  samples=page.evaluate('samples');assert all(s['display']<100 or s['committed'] for s in samples)
  for prefix in ['photo','app','music','files']:assert any(s['prefix']==prefix and 90<s['display']<100 and 'Verifying' in s['text'] for s in samples)
  assert page.evaluate('document.documentElement.scrollWidth<=innerWidth') and not errors,errors
  browser.close()
server.shutdown()
print('PASS real Chromium transfer batches:5 aspect-fit photos /3 actual BIN apps /2 MP3 /2 generic files; multipart SHA+size+auth; live93/96/99% SD stages;100% only on commit;duplicate IDs,6-photo rejection,cancel stops queue,SD failure never100,320px right percent and no JS errors')
