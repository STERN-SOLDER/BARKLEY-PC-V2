const fs=require('fs'),vm=require('vm'),assert=require('assert');const html=fs.readFileSync(process.argv[2],'utf8');
const script=html.slice(html.indexOf('let preferenceRevision='),html.indexOf('async function refreshStatus('));
class E{constructor(type=''){this.type=type;this.value='';this.checked=false;this.children=[];this.disabled=false;this.hidden=false;this.dataset={};}replaceChildren(){this.children=[];}append(e){this.children.push(e);}querySelectorAll(){return [];}}
const ids={},get=id=>ids[id]||=(new E());
const keys=['theme','menuSize','splash','haptics','encoderReversed','chargeCeiling','idleLED','energySaving','wifiEnabled','hapticLevel','ledLevel'];
const fields=keys.map(k=>{const e=get('pref'+k);e.dataset.pref=k;e.type=['splash','haptics','encoderReversed','energySaving','wifiEnabled'].includes(k)?'checkbox':'select';return e;});
const config={ok:true,revision:1,hapticLevel:2,ledLevel:3,theme:0,menuSize:1,splash:1,haptics:1,encoderReversed:0,chargeCeiling:80,idleLED:0,energySaving:0,wifiEnabled:0,themes:[{id:0,name:'Gold',color:0xfe60},{id:1,name:'Green',color:0x7e0}],ledEffects:['Cyan','Gold','Red','Violet','Rainbow']};
const calls=[],messages=[];let fail=false,css='';const ctx={document:{querySelectorAll:()=>fields,createElement:()=>new E(),documentElement:{style:{setProperty:(k,v)=>{css=v;}}}},$:get,busy:false,session:'token',deviceChipId:9,TextEncoder,clearTimeout(){},setTimeout(){return 42;},message:(...m)=>messages.push(m),friendly:e=>e.message,refreshStatus:async()=>{},api:async(path,data)=>{calls.push({path,data});if(path==='/api/preferences'){if(fail&&data)throw Error('save failed');if(data)Object.assign(config,Object.fromEntries(Object.entries(data).map(([k,v])=>[k,Number(v)])));return config;}if(path==='/api/keyboard')return {mode:'gpio',active:'gpio',automatic:false,ready:true,status:'Manual selection'};if(path==='/api/scan')return {message:'Scan complete',scanning:false,networks:[{ssid:'Router',rssi:-60,open:false}]};return {message:'Connecting'};}};
vm.createContext(ctx);vm.runInContext(script,ctx);
(async()=>{
 await ctx.loadPreferences();fields[9].value='5';await fields[9].onchange();assert.equal(config.hapticLevel,5);fields[10].value='1';await fields[10].onchange();assert.equal(config.ledLevel,1);assert.equal(fields[5].value,'80');assert.equal(get('prefLED').children.length,5);
 fields[4].checked=true;await fields[4].onchange();assert.equal(config.encoderReversed,1);assert.equal(calls.at(-1).data.encoderReversed,'1');assert(!fields[4].disabled);
 fail=true;fields[5].value='90';await fields[5].onchange();assert.equal(fields[5].value,'80');assert(messages.some(m=>m[1]==='save failed'));fail=false;
 fields[7].checked=true;await fields[7].onchange();assert(get('preferenceEffective').textContent.includes('all LEDs are OFF'));
 get('networkList').value='__manual';get('networkName').value='hidden-router';get('networkPassword').value='pass1234';get('networkForm').onsubmit({preventDefault(){}});await new Promise(setImmediate);assert(calls.some(c=>c.path==='/api/network'&&c.data.ssid==='hidden-router'));
 get('networkName').value='Дом'.repeat(20);const n=calls.length;get('networkForm').onsubmit({preventDefault(){}});assert.equal(calls.length,n);
 get('networkName').value='open';get('networkOpen').checked=true;get('networkForm').onsubmit({preventDefault(){}});await new Promise(setImmediate);assert(calls.some(c=>c.path==='/api/network'&&c.data.open==='1'&&c.data.password===''));
 get('showPassword').checked=true;get('showPassword').onchange();assert.equal(get('networkPassword').type,'text');await get('refreshNetworks').onclick();assert(get('networkList').children.some(e=>e.value==='Router'));
 ctx.deviceChipId=0;await ctx.loadPreferences();assert(get('systemPreferences').hidden&&get('disconnectNetwork').hidden);
 console.log('PASS actual web Preference/Wi-Fi JS: mirrored nine fields, single-field atomic save/failure rollback, energy overrides, manual hidden network without selector requirement, UTF-8 byte limits, open network, password reveal, refreshed list and V1 fallback');
})().catch(e=>{console.error(e);process.exit(1)});
