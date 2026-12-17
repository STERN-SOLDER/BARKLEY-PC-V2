const {chromium}=require('playwright'),assert=require('assert');
const html=require('./load_html.cjs')(process.argv[2]).replaceAll('__BPC_CHIP_ID__','9').replaceAll('__BPC_APP_MAX__','4194304');
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.STERN_TEST_CHROMIUM||'/usr/bin/chromium',args:JSON.parse(process.env.STERN_CHROME_ARGS||'["--no-sandbox"]')});
 const page=await browser.newPage({viewport:{width:320,height:844}}),errors=[],calls=[];
 page.on('pageerror',error=>errors.push(error.message));
 let folders=[{name:'Фото',path:'/Фото',directory:true}],job=null,polls=0;
 const longName='фото'.repeat(23)+'.bmp';
 const preferences={ok:true,revision:0,haptics:1,buttonHaptics:1,encoderReversed:0,hapticLevel:2,theme:0,menuSize:1,splash:1,idleLED:0,ledLevel:3,chargeCeiling:0,energySaving:0,wifiEnabled:0,lidOpen:true,screenBlanked:false,themes:[{id:0,name:'Gold',color:0xfe60,dim:0x9300}],ledEffects:['Cyan']};
 await page.route('http://stern.test/**',async route=>{
  const req=route.request(),url=new URL(req.url()),data=new URLSearchParams(req.postData()||'');
  calls.push({path:url.pathname,method:req.method(),body:Object.fromEntries(data),token:req.headers()['x-bpc-token']});
  if(url.pathname==='/')return route.fulfill({contentType:'text/html; charset=utf-8',body:html});
  let response={ok:true,message:'OK'};
  if(url.pathname==='/api/status')response={ok:true,token:'test',sd:true,storage:true,chipId:9,appMaxSize:4194304,version:'0.8.15-s3',clock:'12:34:56',date:'30.11.2026',network:'AP'};
  if(url.pathname==='/api/preferences')response=preferences;
  if(url.pathname==='/api/keyboard')response={ok:true,mode:'gpio',active:'gpio',automatic:false,ready:true,status:'Manual'};
  if(url.pathname==='/api/files')response={ok:true,path:url.searchParams.get('path')||'/',next:0,files:url.searchParams.get('kind')==='file'?[...folders,{name:longName,path:'/'+longName,directory:false,size:153600}]:url.searchParams.get('kind')==='app'?[{name:'images.bin',size:1048576}]:[]};
  if(url.pathname==='/api/fs/remove'){
   assert.equal(req.headers()['x-bpc-token'],'test');assert.deepEqual(Object.fromEntries(data),{path:'/Фото',confirm:'1'});
   polls=0;response=job={ok:true,id:9,state:'running',files:0,folders:0};
  }
  if(url.pathname==='/api/fs/job'){
   assert.equal(req.headers()['x-bpc-token'],'test');assert.equal(url.searchParams.get('id'),'9');
   if(data.get('cancel')==='1')response=job={...job,state:'cancelled',files:1};
   else if(++polls<3)response=job;else{folders=[];response=job={...job,state:'done',files:3,folders:2};}
  }
  if(url.pathname==='/api/mkdir'){assert.equal(req.headers()['x-bpc-token'],'test');assert.equal(data.get('path'),'/новая папка');folders.push({name:'новая папка',path:'/новая папка',directory:true});}
  return route.fulfill({contentType:'application/json; charset=utf-8',body:JSON.stringify(response)});
 });
 await page.goto('http://stern.test/');await page.waitForFunction(()=>deviceReady&&session==='test');await page.locator('#tab-files').click();await page.waitForFunction(()=>document.getElementById('filesPath').textContent==='/');
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
 assert.equal(await page.locator('.file-delete').count(),2);
 assert(!await page.locator('#cancelFiles').isVisible()&&!await page.locator('#filesMore').isVisible());
 page.once('dialog',dialog=>{assert(dialog.message().includes('ALL files and subfolders'));dialog.dismiss();});await page.locator('.file-delete').first().click();assert(!calls.some(x=>x.path==='/api/fs/remove'));
 page.once('dialog',dialog=>dialog.accept());await page.locator('.file-delete').first().click();await page.waitForFunction(()=>!document.getElementById('cancelFiles').hidden);assert(await page.locator('#filesCreate').isDisabled());await page.locator('#cancelFiles').click();await page.waitForFunction(()=>document.getElementById('filesStatus').textContent.includes('Deletion stopped'));
 page.once('dialog',dialog=>dialog.accept());await page.locator('.file-delete').first().click();await page.waitForFunction(()=>document.getElementById('filesStatus').textContent.includes('Deleted 3 files and 2 folders'));assert.equal(await page.locator('.file-delete').count(),1);
 await page.locator('#filesFolderName').fill('новая папка');await page.locator('#filesCreate').click();await page.waitForFunction(()=>document.getElementById('filesStatus').textContent==='Folder created.');assert.equal(await page.locator('.file-delete').count(),2);
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
 assert(!await page.locator('#cancelFiles').isVisible()&&!await page.locator('#filesMore').isVisible());
 if(process.env.STERN_WEB_SCREENSHOT)await page.screenshot({path:process.env.STERN_WEB_SCREENSHOT,fullPage:true});
 await page.locator('#tab-apps').click();await page.waitForSelector('.app-delete');assert(await page.locator('.app-delete').isVisible());assert.deepEqual(errors,[]);
 await browser.close();console.log('PASS Chromium file manager320px: root, long UTF8 names without overflow, visible Delete, recursive confirmation/dismiss, tokenized exact target, job/cancel/partial counts, mkdir and Applications Delete');
})().catch(error=>{console.error(error);process.exit(1)});
