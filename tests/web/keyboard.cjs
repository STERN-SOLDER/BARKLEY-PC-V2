const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(process.argv[2],'utf8');const begin=html.indexOf('let preferenceRevision='),end=html.indexOf('\nfor(const e of prefElements())e.onchange=',begin);const script=html.slice(begin,end);
const ids={};const get=id=>ids[id]||=( {value:'',checked:false,disabled:true,textContent:'',replaceChildren(){},append(){}} );
let saved={ok:true,mode:'gpio',active:'gpio',automatic:false,ready:true,verifying:false,status:'Manual selection'};let allow=false,fail=false;const calls=[],warnings=[],messages=[];
const ctx={document:{querySelectorAll:()=>[],createElement:()=>({}),documentElement:{style:{setProperty(){}}}},$:get,busy:false,session:'token',deviceChipId:9,confirm:s=>{warnings.push(s);return allow;},message:(...args)=>messages.push(args),friendly:e=>e.message,
 api:async(path,data)=>{calls.push({path,data});assert.equal(path,'/api/keyboard');if(data){if(fail)throw Error('Save failed');assert.equal(data.confirm,'1');saved={...saved,mode:data.mode,automatic:data.mode==='auto',active:data.mode==='auto'?'fifo':data.mode,verifying:data.mode==='auto'};}return {...saved};}};
vm.createContext(ctx);vm.runInContext(script,ctx);
(async()=>{
 await ctx.loadKeyboard();assert.equal(get('keyboardMode').value,'gpio');assert(!get('keyboardAuto').checked&&!get('keyboardMode').disabled);
 get('keyboardMode').value='fifo';await get('keyboardMode').onchange();assert.equal(saved.mode,'gpio');assert.equal(get('keyboardMode').value,'gpio');assert.equal(calls.filter(c=>c.data).length,0);assert(warnings[0].includes('PuTTY')&&warnings[0].includes('keypad gpio')&&warnings[0].includes('restart'));
 allow=true;get('keyboardMode').value='fifo';await get('keyboardMode').onchange();assert.equal(saved.mode,'fifo');assert.equal(calls.filter(c=>c.data).length,1);
 get('keyboardAuto').checked=true;await get('keyboardAuto').onchange();assert.equal(saved.mode,'auto');assert(get('keyboardAuto').checked&&get('keyboardMode').disabled);
 saved.active='gpio';saved.verifying=false;saved.status='GPIO / FIFO not verified';await ctx.loadKeyboard();assert.equal(get('keyboardMode').value,'gpio');assert(messages.at(-1)[1].includes('not verified'));
 get('keyboardAuto').checked=false;await get('keyboardAuto').onchange();assert.equal(saved.mode,'gpio');assert(!get('keyboardMode').disabled);
 fail=true;get('keyboardMode').value='fifo';await get('keyboardMode').onchange();assert.equal(saved.mode,'gpio');assert.equal(get('keyboardMode').value,'gpio');assert(messages.at(-1)[1].includes('Save failed')&&messages.at(-1)[2]);fail=false;
 ctx.busy=true;const n=calls.length;await ctx.changeKeyboard('fifo');assert.equal(calls.length,n);ctx.busy=false;
 ctx.session='';await ctx.changeKeyboard('fifo');assert.equal(calls.length,n);
 console.log('PASS actual web Keyboard JS: warning before POST, cancel without mutation, confirmed GPIO/FIFO/AUTO, live Auto fallback status, checkbox/manual lock, failure restores persisted selection, busy/session guards');
})().catch(e=>{console.error(e);process.exit(1)});
