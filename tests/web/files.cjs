const {chromium}=require('playwright'),fs=require('fs'),assert=require('assert'),crypto=require('crypto');
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.STERN_TEST_CHROMIUM||'/usr/bin/chromium',args:JSON.parse(process.env.STERN_CHROME_ARGS||'["--no-sandbox"]')});
 const html=require('./load_html.cjs')(process.argv[2]).replaceAll('__BPC_CHIP_ID__','9').replaceAll('__BPC_APP_MAX__','4194304').replace('});init();','});');
 const page=await browser.newPage({viewport:{width:390,height:844}});const errors=[];page.on('pageerror',e=>errors.push(e.message));const requests=[];let uploaded=false;
 await page.route('http://stern.test/**',async route=>{const req=route.request(),u=new URL(req.url());requests.push({path:u.pathname,query:u.search,body:req.postData(),headers:req.headers()});
  if(u.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(u.pathname==='/api/files'){const dir=u.searchParams.get('path');const files=dir==='/roms'?[{name:'gba',path:'/roms/gba',directory:true,size:0}]:dir==='/roms/gba'?[{name:'Harry Potter.gba',path:'/roms/gba/Harry Potter.gba',directory:false,size:123},...(uploaded?[{name:'тест.txt',path:'/roms/gba/тест.txt',directory:false,size:4}]:[])]:[];return route.fulfill({contentType:'application/json',body:JSON.stringify({ok:true,path:dir,files,next:0})});}
  if(u.pathname==='/api/upload'){assert.equal(req.headers()['x-bpc-token'],'test');assert.equal(req.headers()['x-content-sha256'],crypto.createHash('sha256').update('test').digest('hex'));assert.equal(req.headers()['x-file-size'],'4');assert.equal(u.searchParams.get('path'),'/roms/gba/тест.txt');uploaded=true;return route.fulfill({contentType:'application/json',body:JSON.stringify({ok:true,message:'Saved'})});}
  return route.fulfill({contentType:'application/json',body:JSON.stringify({ok:true,message:'OK'})});
 });
 await page.goto('http://stern.test');await page.evaluate(()=>{session='test';deviceReady=true;});await page.evaluate(()=>{filesPath='/roms';});await page.locator('[data-tab=files]').click();await page.getByRole('button',{name:'Open',exact:true}).click();await page.waitForFunction(()=>document.getElementById('filesPath').textContent==='/roms/gba');
 const link=page.getByRole('link',{name:'Download',exact:true});assert((await link.getAttribute('href')).includes('token=test'));assert((await link.getAttribute('href')).includes(encodeURIComponent('/roms/gba/Harry Potter.gba')));
 await page.locator('#filesFolderName').fill('my saves');await page.locator('#filesCreate').click();await page.waitForFunction(()=>document.getElementById('filesFolderName').value==='');assert(requests.some(x=>x.path==='/api/mkdir'&&x.body.includes('my+saves')));
 await page.locator('#anyFiles').setInputFiles({name:'тест.txt',mimeType:'application/octet-stream',buffer:Buffer.from('test')});await page.locator('#sendFiles').click();await page.waitForFunction(()=>document.getElementById('filesStatus').textContent.includes('verified and saved'));assert(uploaded);assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
                                                                                         
 const data=crypto.randomBytes(1048597);const result=await page.evaluate(async arr=>{const f=new File([new Uint8Array(arr)],'large.bin');return await hashFile(f);},Array.from(data));assert.equal(result,crypto.createHash('sha256').update(data).digest('hex'));
 await page.evaluate(()=>{filesCancel=true;});assert(await page.evaluate(async()=>{try{await hashFile(new File(['x'],'cancel.bin'));return false;}catch(e){return e.message==='Transfer cancelled.';}}));
 for(const bad of ['../bad','/bad','bpc_tmp','AUX/name','trailing.'])assert(!await page.evaluate(name=>goodFileName(name),bad));assert(await page.evaluate(()=>goodFileName('тест.gba')));
 assert.deepEqual(errors,[]);await browser.close();console.log('PASS actual Chromium web Files: tab/folder navigation, mkdir, tokenized native download links, streamed hash and multipart upload with exact path/SHA/size, cancellation, UTF8 names and mobile layout');
})().catch(e=>{console.error(e);process.exit(1)});
