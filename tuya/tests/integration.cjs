// Real TS DeviceKit adapter, real C dispatcher. No Tuya account, radio or audio.
const assert = require('node:assert/strict');
const path = require('node:path');
const fs = require('node:fs');
const readline = require('node:readline');
const {spawn} = require('node:child_process');
const compile = require('../panel/tools/compile.cjs');
require.extensions['.ts']=(module, filename)=>module._compile(compile(filename),filename);
const {Bridge}=require('../panel/src/devices/bridge.ts');
const {deviceSchema}=require('../panel/src/devices/schema.ts');
const contract = deviceSchema.map(({id,code,name,mode,property,type})=>({id,code,name,mode,property,type,attr:0,standarded:0}));
const file=path.resolve(__dirname,'../dps.json');
if (process.argv[2]==='--export') {
  fs.writeFileSync(file,JSON.stringify(contract,null,2)+'\n');
  process.exit(0);
}
assert.deepEqual(contract,JSON.parse(fs.readFileSync(file)));
assert.deepEqual(contract.map(x=>x.id),Array.from({length:14},(_,i)=>101+i));
const proc=spawn(process.argv[2],[],{stdio:['pipe','pipe','inherit']});
const rl=readline.createInterface({input:proc.stdout});
const queue=[];
rl.on('line',data=>queue.shift()(JSON.parse(data)));
const input=cmd=>new Promise(resolve=>{queue.push(resolve);proc.stdin.write(cmd+'\n')});
let receive, model, reply;
const kit={
  onDpDataChange(cb){receive=cb},onDeviceOnlineStatusUpdate(){},
  getDeviceInfo({success}){success({deviceId:'local',isOnline:true})},
  publishDps({dps,success}){
    assert.deepEqual(Object.keys(dps),['101']);
    reply=input(dps[101]).then(out=>{
      // Deliver the actual order, one DP at a time.
      for(const key of [...Object.keys(out.dps).filter(k=>k!=='102'),'102'])
        if (out.dps[key]) receive({deviceId:'local',dps:{[key]:out.dps[key]}});
      return out;
    });
    success(true);
  }
};
const panel=new Bridge(kit,'local',m=>model=m);
async function send(cmd){
  const prev=reply;
  panel.send(cmd);
  assert.notEqual(reply,prev);
  const out=await reply;
  assert.equal(model.pending,'');
  return out;
}
function ack(out,expected){assert.equal(JSON.parse(out.dps[102]).result,expected)}
(async()=>{
  panel.start();
  ack(await reply,'ok');
  assert.equal(model.phones.length,8);assert.equal(model.state.auto,true);
  await input('!norc');await send({op:'refresh'});
  assert.equal(model.state.rc,false);
  const before=reply;
  panel.send({op:'next'});assert.equal(before,reply);assert.match(model.notice,/手机遥控/);
  const key='{"q":"fdce1122","op":"next"}';
  ack(await input('{"q":"fdce1121","op":"prev"}'),'unsupported');
  await input('!rc');await send({op:'refresh'});
  assert.equal(model.state.rc,true);
  const play=await send({op:'play'});ack(play,'ok');
  assert.equal(play.key,'play');assert.equal(play.keys,1);
  assert.equal(model.state.bt,'connected'); // A key being sent does not imply A2DP started.
  await input('!playing');await send({op:'refresh'});
  assert.equal(model.state.bt,'playing');
  assert.equal((await send({op:'prev'})).key,'prev');
  assert.equal((await send({op:'next'})).key,'next');
  assert.equal((await input(key)).keys,4);assert.equal((await input(key)).keys,4);
  const pause=await send({op:'pause'});assert.equal(pause.keys,5);assert.equal(pause.key,'pause');
  await input('!preview');ack(await input('{"q":"fdce1123","op":"pause"}'),'busy');
  await input('!keyfail');await send({op:'refresh'});ack(await send({op:'next'}),'failed');
  assert.match(model.notice,/操作失败/);
  await input('!idle');await send({op:'refresh'});
  assert.equal((await send({op:'prefer',id:model.phones[1].id})).picked,'BBAACCDD0001');
  await send({op:'auto',on:false});assert.equal(model.state.auto,false);
  await send({op:'scan'});
  assert.equal(model.speakers.length,12);
  assert.equal(model.speakers[3].name,'Test');
  const [left,right]=model.speakers.map(s=>s.id);
  assert.equal((await send({op:'route',left,right})).writes,1);
  assert.deepEqual(model.names,['卧室 "0"','卧室 "1"']);
  assert.equal(model.state.left,left);
  await send({op:'swap'});assert.equal(model.state.left,right);
  const duplicate='{"q":"1234abcd","op":"swap"}';
  assert.equal((await input(duplicate)).writes,3);
  assert.equal((await input(duplicate)).writes,3);
  const cue='{"q":"0123eeee","op":"channels"}';
  for(let i=0;i<2;i++)assert.equal((await input(cue)).tests,1);
  await input('!busy');ack(await send({op:'channels'}),'busy');
  assert.equal((await send({op:'stop'})).stopped,true);
  await input('!io');ack(await send({op:'swap'}),'failed');
  await input('!same');await send({op:'scan'});ack(await send({op:'route',left,right}),'invalid');
  await input('!offline');ack(await send({op:'pair'}),'offline');
  await input('!retry');await send({op:'refresh'});
  await input('!idle');await send({op:'scan'});
  await send({op:'route',left,right:''});assert.equal(model.state.right,'');
  ack(await send({op:'swap'}),'empty');
  ack(await send({op:'pair'}),'busy');
  ack(await send({op:'forget',id:model.phones.at(-1).id}),'ok');
  assert.equal(model.phones.length,7);
  await send({op:'pair'});assert.equal(model.state.pair,120);
  await input('!empty');ack(await send({op:'scan'}),'empty');assert.equal(model.speakers.length,0);
  ack(await input('{"q":"abcdeeee","op":"route","left":"123456789ABC","right":""}'),'not_found');
  for(const bad of ['not json','null','{}','{','{"op":"stop"}','a'.repeat(300)])assert.ok(!(await input(bad)).dps[102]);
  assert.ok(!(await input('{"op":"stop","q":"ABCD3210","other":[[1]]}')).dps[102]);
  console.log('Ray → DP 101 → production C → 102–114 → Ray: OK');
})().catch(err=>{console.error(err);process.exitCode=1;}).finally(()=>{panel.close();proc.stdin.end()});
