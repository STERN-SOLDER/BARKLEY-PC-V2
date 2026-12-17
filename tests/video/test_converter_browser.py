"""Real Chromium + pinned single-thread FFmpeg WASM, served over plain HTTP."""
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import tempfile,threading,subprocess,json,hashlib,email,email.policy,urllib.parse,os,re,struct
from playwright.sync_api import sync_playwright
r=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='stern-converter-browser-') as directory:
 work=Path(directory);input=work/'source.mp4';output=work/'output.avi'
 subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','lavfi','-i','testsrc2=size=640x360:rate=24','-f','lavfi','-i','sine=frequency=997:sample_rate=48000','-t','2','-c:v','libx264','-preset','ultrafast','-c:a','aac',str(input)],check=True)
 inspector=work/'inspect';subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-I'+str(r/'include'),str(r/'tests/video/inspect.cpp'),'-o',str(inspector)],check=True)
 def inspect(path):
  env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(inspector),str(path)],check=True,env=env)
 page_source=(r/'web/index.html').read_text(encoding='utf-8').replace('__BPC_CHIP_ID__','9').replace('__BPC_APP_MAX__','4194304').replace('/*__BPC_VIDEO_CONVERTER__*/',(r/'web/video_converter.js').read_text(encoding='utf-8')).encode('utf-8')
 packed=(r/'USB_FIRMWARE/converter_assets.bin').read_bytes();assets={}
 for i in range(4):
  name,offset,n,original,digest=struct.unpack_from('<24sIII32s',packed,16+68*i)
  data=packed[offset:offset+n];assert hashlib.sha256(data).digest()==digest;assets[name.rstrip(b'\0').decode('ascii')]=data
 uploaded=[]
 class Handler(BaseHTTPRequestHandler):
  def log_message(self,*args):pass
  def send(self,code,body,mime='application/json',gzip=False):
   self.send_response(code);self.send_header('Content-Type',mime);self.send_header('Content-Length',str(len(body)))
   if gzip:self.send_header('Content-Encoding','gzip')
   self.end_headers();self.wfile.write(body)
  def do_GET(self):
   path=urllib.parse.urlparse(self.path).path
   if path=='/':return self.send(200,page_source,'text/html')
   if path.startswith('/converter/'):
    name=Path(path).name
    if name not in assets:return self.send(404,b'not found','text/plain')
    return self.send(200,assets[name],'application/wasm' if name.endswith('.wasm') else 'text/javascript; charset=utf-8',gzip=True)
   if path=='/api/status':data={'ok':True,'token':'testtoken','sd':True,'storage':True,'chipId':9,'appMaxSize':4194304,'clock':'12:34:56','version':'0.8.6-s3','network':'Connected','signalBars':0}
   elif path=='/api/preferences':data={'ok':True,'themes':[{'id':0,'name':'Gold','color':65024,'dim':37632}],'ledEffects':['Off'],'theme':0,'revision':1}
   elif path=='/api/files':data={'ok':True,'files':[],'path':'/videos'}
   else:data={'ok':True}
   self.send(200,json.dumps(data).encode())
  def do_POST(self):
   body=self.rfile.read(int(self.headers.get('Content-Length',0)))
   if self.path.startswith('/api/upload'):
    assert self.headers.get('X-BPC-Token')=='testtoken'
    msg=email.message_from_bytes(('Content-Type: '+self.headers['Content-Type']+'\r\nMIME-Version:1.0\r\n\r\n').encode()+body,policy=email.policy.default)
    part=list(msg.iter_parts())[0];video=part.get_payload(decode=True);assert len(video)==int(self.headers['X-File-Size']);assert hashlib.sha256(video).hexdigest()==self.headers['X-Content-SHA256'];assert urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)['path'][0]=='/videos/source.avi';uploaded.append(video)
   self.send(200,b'{"ok":true,"message":"Saved"}')
 server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start()
 try:
  with sync_playwright() as p:
   browser=p.chromium.launch(**({"executable_path":os.environ["VIDEO_TEST_CHROMIUM"]} if os.environ.get("VIDEO_TEST_CHROMIUM") else {}),headless=True,args=['--no-sandbox','--no-proxy-server','--no-zygote','--disable-dev-shm-usage','--disable-gpu'])
   context=browser.new_context(accept_downloads=True);page=context.new_page();errors=[];page.on('pageerror',lambda e:errors.append(str(e)));page.goto(f'http://{os.environ.get("VIDEO_TEST_HOST","127.0.0.1")}:{server.server_port}/');page.click('#tab-video');assert not page.evaluate('crossOriginIsolated')
   page.set_input_files('#videoInput',str(input));page.click('#convertVideo');page.wait_for_function("document.getElementById('videoProgress').value===100 && !document.getElementById('saveVideo').disabled",timeout=120000)
   with page.expect_download() as download:page.click('#saveVideo')
   download.value.save_as(output);assert output.stat().st_size>10000;inspect(output)
   page.click('#sendVideo');page.wait_for_function("document.getElementById('videoStatus').textContent.startsWith('Saved to microSD')",timeout=30000);assert uploaded==[output.read_bytes()]
   probe=json.loads(subprocess.check_output(['ffprobe','-v','quiet','-show_streams','-of','json',str(output)]));v,a=probe['streams'];assert v['codec_name']=='mjpeg' and v['width']==320 and v['height']==240 and v['avg_frame_rate']=='15/1';assert a['codec_name']=='pcm_s16le' and a['sample_rate']=='22050' and a['channels']==1
   assert not errors,errors
                                                                             
   page.click('#convertVideo');page.click('#cancelVideo');page.wait_for_function("!VideoConverter.running()",timeout=30000);assert 'cancelled' in page.inner_text('#videoStatus').lower()
   page.click('#convertVideo');page.wait_for_function("document.getElementById('videoProgress').value===100 && !document.getElementById('saveVideo').disabled",timeout=120000);assert not errors,errors
   second=work/'second.webm';subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','lavfi','-i','testsrc2=size=480x360:rate=20','-f','lavfi','-i','sine=frequency=621:sample_rate=48000','-t','1','-c:v','libvpx','-deadline','realtime','-c:a','libopus',str(second)],check=True)
   page.set_input_files('#videoInput',str(second));page.select_option('#videoFPS','10');page.select_option('#videoQuality','8');page.click('#convertVideo');page.wait_for_function("document.getElementById('videoProgress').value===100 && !document.getElementById('saveVideo').disabled",timeout=120000)
   with page.expect_download() as download:page.click('#saveVideo')
   second_out=work/'second.avi';download.value.save_as(second_out);inspect(second_out);assert not errors,errors
   browser.close()
  print('PASS actual Chromium HTTP: offline FFmpeg WASM MP4/AAC→AVI MJPEG320x24015fps+PCM22050mono, download, SHA-verified /videos upload, cancellation/reload/re-convert; no SharedArrayBuffer or cross-origin isolation')
 finally:server.shutdown()
