const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(process.argv[2],'utf8');
const descriptor=html.split('\n').find(s=>s.startsWith('function appDescriptor('));
const refresh=html.split('\n').find(s=>s.startsWith('async function refreshStatus('));
assert(descriptor&&refresh);
const actual=new Uint8Array(fs.readFileSync(process.argv[3]));
async function run(chip){
 const elements={};let status={token:'test',sd:true,storage:true,version:'0.6.3-s3',network:'AP',clock:'12:00'};
 const c={deviceChipId:null,appMaxSize:0,BUILT_CHIP_ID:chip,BUILT_APP_MAX:chip===9?0x400000:0x140000,DataView,Uint8Array,Error,api:async()=>status,$:id=>elements[id]||=( {} ),message(){},setButtons(){}};
 vm.createContext(c);vm.runInContext(descriptor+'\n'+refresh,c);
 assert.throws(()=>c.appDescriptor(actual),/Wait for/);
 await c.refreshStatus();assert.equal(c.deviceChipId,chip);assert.equal(c.appMaxSize,c.BUILT_APP_MAX);
 if(chip===9){const info=c.appDescriptor(actual);assert.equal(info.role,'STERN_MP3_PLAYER_V1');assert.equal(info.id,'mp3_player');assert.equal(info.version,process.argv[4]||'2.2.0-s3');}
 else assert.throws(()=>c.appDescriptor(actual),/Wrong platform: file ESP32-S3, device ESP32 V1/);
 status.chipId=9;status.appMaxSize=0x400000;await c.refreshStatus();assert.equal(c.appDescriptor(actual).id,'mp3_player');
 const change=(pos,values)=>{const b=actual.slice();b.set(values,pos);return b;};
 assert.throws(()=>c.appDescriptor(change(12,[0,0])),/file ESP32 V1, device ESP32-S3/);
 assert.throws(()=>c.appDescriptor(new Uint8Array([0x50,0x4b])),/ZIP archive/);
 assert.throws(()=>c.appDescriptor(new Uint8Array(40)),/Invalid application size/);
 assert.throws(()=>c.appDescriptor(change(0,[0])),/Not an ESP application/);
 assert.throws(()=>c.appDescriptor(change(23,[0])),/identity\/hash/);
 assert.throws(()=>c.appDescriptor(change(32,[0,0,0,0])),/identity\/hash/);
 const role=name=>{const b=actual.slice();b.fill(0,80,112);b.set(Buffer.from(name),80);return b;};
 for(const name of ['STERN_SHELL_V1','STERN_UPDATER_V1'])assert.throws(()=>c.appDescriptor(role(name)),/updated over USB/);
 const invalid=actual.slice();invalid.fill(65,80,112);assert.throws(()=>c.appDescriptor(invalid),/Invalid application identity/);
 status.sd=false;await c.refreshStatus();assert.equal(c.deviceReady,false);
 status.sd=true;status.storage=false;await c.refreshStatus();assert.equal(c.deviceReady,false);
 status.storage=true;status.appMaxSize=1000;await c.refreshStatus();assert.throws(()=>c.appDescriptor(actual),/maximum 1000/);
}
(async()=>{await run(9);await run(0);console.log('PASS actual web validator: S3 MP3 accepted, V1/ZIP/system/corrupt/oversize rejected, legacy API embedded-target fallback and SD gating');})().catch(e=>{console.error(e);process.exit(1)});
