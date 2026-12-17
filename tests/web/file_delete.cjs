const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(process.argv[2],'utf8'),code=html.slice(html.indexOf('class FileSHA256'),html.indexOf('function appDescriptor'));
class Element{constructor(){this.children=[];this.value='';this.disabled=false;this.hidden=false;}replaceChildren(){this.children=[];}append(...items){this.children.push(...items);}}
const ids={},requests=[],messages=[],prompts=[],$=id=>ids[id]||=(new Element());
const c={$,document:{createElement:()=>new Element(),querySelectorAll:()=>[]},session:'token',deviceReady:true,busy:false,Uint8Array,Uint32Array,DataView,TextEncoder,Math,Promise,encodeURIComponent,answer:false,
 setTimeout:fn=>fn(),confirm:text=>{prompts.push(text);return c.answer;},setButtons(){},preferenceLock(){},friendly:e=>e.message,message:(id,text)=>messages.push(text),
 api:async(path,data)=>{requests.push({path,data});
  if(path.startsWith('/api/files'))return {path:'/',next:0,files:[{name:'Фото',path:'/Фото',directory:true}]};
  if(path==='/api/fs/remove'){if(c.cancel)vm.runInContext('filesCancel=true',c);return {id:7,state:'running',files:0,folders:0};}
  if(data?.cancel)return {id:7,state:'cancelled',files:1,folders:0};
  if(c.fail)return {id:7,state:'failed',files:2,folders:0,message:'Card removed'};
  return {id:7,state:'done',files:3,folders:2};
 }};
vm.createContext(c);vm.runInContext(code,c);
(async()=>{
 await c.listFiles();const button=$('anyFileList').children[0].children[2];assert.equal(button.textContent,'Delete');
 requests.length=0;await button.onclick();assert.equal(requests.length,0);assert(prompts.at(-1).includes('ALL files and subfolders'));
 c.answer=true;await button.onclick();assert.deepEqual(requests[0],{path:'/api/fs/remove',data:{path:'/Фото',confirm:'1'}});assert.equal(requests[1].path,'/api/fs/job?id=7');assert(messages.at(-1).includes('3 files and 2 folders'));assert(!c.busy&&$('cancelFiles').hidden);
 c.cancel=true;requests.length=0;await c.deleteFile({path:'/Фото',directory:true});assert(requests.some(x=>x.data?.cancel==='1'));assert(messages.at(-1).includes('already removed'));assert(!c.busy);c.cancel=false;
 c.fail=true;await c.deleteFile({path:'/track.mp3',directory:false});assert(messages.at(-1).includes('2 files')&&messages.at(-1).includes('Card removed'));assert(!c.busy);
 for(const state of [{busy:true},{session:''},{deviceReady:false}]){const old={busy:c.busy,session:c.session,deviceReady:c.deviceReady};Object.assign(c,state);requests.length=0;await c.deleteFile({path:'/Фото',directory:true});assert(!requests.length);Object.assign(c,old);}
 console.log('PASS actual file manager Delete: visible controls, explicit recursive confirmation/cancel, exact UTF8 path/token API, job polling, partial deletion reporting, failure/cancel and busy/session/storage gates');
})().catch(e=>{console.error(e);process.exit(1)});
