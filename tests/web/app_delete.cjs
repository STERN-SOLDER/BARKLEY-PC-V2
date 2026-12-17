const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(process.argv[2],'utf8');
const source=html.slice(html.indexOf('async function list(kind)'),html.indexOf("$('refreshImages').onclick"));
class Element{constructor(){this.children=[];this.disabled=false;}replaceChildren(){this.children=[];}append(...items){this.children.push(...items);}}
const ids={},requests=[],messages=[],$=id=>ids[id]||=(new Element());
const c={$,busy:false,session:'session-token',deviceReady:true,answer:false,confirm:()=>c.answer,encodeURIComponent,
 document:{createElement:()=>new Element()},setButtons(){},preferenceLock(){},friendly:e=>e.message,message:(id,text)=>messages.push({id,text}),
 api:async(path,data)=>{requests.push({path,data});if(c.fail)throw Error('Delete failed');return path.startsWith('/api/files')?{files:[{name:'images.bin',size:1024},{name:'notes.txt',size:20}]}:{ok:true,message:'Removed'};}};
vm.createContext(c);vm.runInContext(source,c);
(async()=>{
 await c.list('app');const rows=$('appFiles').children;assert.equal(rows.length,2);
 const button=rows[0].children[2];assert.equal(button.textContent,'Delete');assert(button.className.includes('app-delete'));assert(!button.disabled);assert.equal(rows[1].children.length,2);
 requests.length=0;await button.onclick();assert.equal(requests.length,0);                          
 c.answer=true;await button.onclick();assert.deepEqual(requests[0],{path:'/api/apps/remove',data:{id:'images',confirm:'1'}});assert(requests[1].path.includes('kind=app'));assert(!c.busy);
 for(const state of [{busy:true},{session:''},{deviceReady:false}]){const previous={busy:c.busy,session:c.session,deviceReady:c.deviceReady};Object.assign(c,state);requests.length=0;await c.deleteApplication('images.bin');assert.equal(requests.length,0);Object.assign(c,previous);}
 requests.length=0;await c.deleteApplication('../images.bin');assert.equal(requests.length,0);
 c.fail=true;await c.deleteApplication('images.bin');assert(!c.busy&&messages.at(-1).text==='Delete failed');
 assert(html.includes('<option value="fit" selected>'));
 console.log('PASS actual Applications web UI: visible Delete button, cancellation, confirmation+exact app ID, refreshed list, busy/session/storage gates, invalid paths, failure cleanup; Fit image default');
})().catch(e=>{console.error(e);process.exit(1)});
