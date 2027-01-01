const assert = require('node:assert/strict');
const { test } = require('node:test');
const compile = require('../tools/compile.cjs');
require.extensions['.ts'] = (mod, filename) => mod._compile(compile(filename), filename);
require('../src/i18n.ts').setLocale('zh-CN');
const { Bridge } = require('../src/devices/bridge.ts');
const { deviceSchema } = require('../src/devices/schema.ts');

const state = { bt: 'idle', audio: 'idle', auto: true, pair: 0, code: 0,
  left: '', right: '', rssi: -61, lost: 0 };
const a = '111111111111', b = 'ABCDEF123456';
function start(t, id = 'dev', storage) {
  const sent = [], calls = [], events = {};
  const kit = {
    onDpDataChange(fn) { events.dp = fn; },
    offDpDataChange(fn) { if (fn === events.dp) delete events.dp; },
    onDeviceOnlineStatusUpdate(fn) { events.online = fn; },
    offDeviceOnlineStatusUpdate(fn) { if (fn === events.online) delete events.online; },
    getDeviceInfo(opts) { opts.success({ deviceId: id, isOnline: true, dps: { 103: JSON.stringify(state) } }); },
    publishDpsBase(opts) {
      assert.equal(opts.deviceId, id);
      assert.deepEqual(Object.keys(opts.dps), ['101']);
      assert.deepEqual(opts.pipelines, [0, 1]);
      assert.equal(opts.mode, 2);
      assert.ok(Buffer.byteLength(opts.dps[101]) <= 255);
      const cmd = JSON.parse(opts.dps[101]);
      assert.match(cmd.q, /^[a-f0-9]{8}$/);
      sent.push(cmd);
      calls.push(opts);
      opts.success(true);
    },
  };
  let model;
  const bridge = new Bridge(kit, id, m => { model = m; }, storage);
  bridge.start();
  const report = (values, deviceId = id) => events.dp({ deviceId, dps: Object.fromEntries(
    Object.entries(values).map(([n,v]) => [n, JSON.stringify(v)])) });
  const ack = (dps = {}, result = 'ok') => report({ 102: { q: sent.at(-1).q, result }, ...dps });
  t.after(() => bridge.close());
  return { sent, calls, events, report, ack, bridge, get m() { return model; } };
}

test('IDE object schema covers 101 wr and 102–114 ro', () => {
  assert.equal(deviceSchema.length, 14);
  deviceSchema.forEach((d, i) => {
    assert.equal(d.id, i + 101);
    assert.equal(d.mode, i ? 'ro' : 'wr');
    assert.equal(d.type, 'obj');
    assert.deepEqual(d.property, { type: 'string', maxlen: 255 });
  });
});
test('missing launch id does not install handlers or send commands', t => {
  const x = start(t, '');
  assert.equal(x.m.link, 'missing'); assert.equal(x.sent.length, 0); assert.deepEqual(x.events, {});
});
test('refresh observes only fresh reports and matching device/ack, no optimistic mutation', t => {
  const x = start(t);
  assert.equal(x.m.state, undefined);
  assert.equal(x.sent[0].op, 'refresh');
  x.report({103:state,102:{q:x.sent[0].q,result:'ok'}}, 'wrong');
  assert.equal(x.m.state, undefined);
  x.report({103:state,102:{q:'wrong',result:'ok'}});
  assert.equal(x.m.pending,'refresh');
  x.ack();
  x.bridge.send({ op:'auto', on:false });
  x.bridge.send({ op:'pair' });
  assert.equal(x.sent.length, 2);
  assert.equal(x.m.state.auto, true);
  x.ack();
  assert.equal(x.m.state.auto, true);
  x.report({103:{...state,auto:false}});
  assert.equal(x.m.state.auto, false);
  x.calls.at(-1).fail();
  assert.equal(x.m.error,false);
});
test('paged phones, bad data, duplicate IDs and pairing interlock', t => {
  const x = start(t);
  x.ack({103:{...state,bt:'connected'},104:[[a,'手机 一',true],[b,'手机 二',false]],
    105:[[b,'重复',false],['bad','无效',false]],106:[],107:'oops'});
  assert.deepEqual(x.m.phones.map(p=>p.name),['手机 一','手机 二']);
  x.bridge.send({op:'pair'});
  assert.match(x.m.notice,/先断开/);
  x.bridge.send({op:'forget',id:'000000000001'});
  assert.equal(x.sent.length,1);
  x.report({104:[],105:[]});
  assert.equal(x.m.phones.length,0);
  x.events.dp({deviceId:'dev',dps:{103:'{'}});
  assert.equal(x.m.state,undefined);
  assert.equal(x.m.error,true);
});
test('route requires an explicit successful scan, distinct known IDs and fresh pages', t => {
  const x = start(t);
  x.ack({103:state,108:[[a,'音箱']],113:[[b,'音箱']]});
  const route = {op:'route',left:a,right:b};
  x.bridge.send(route);
  assert.equal(x.sent.length,1);
  x.bridge.send({op:'scan'});
  assert.equal(x.m.speakers.length,0);
  x.report({108:[[a,'音箱']],113:[[b,'音箱']]});
  x.ack();
  x.bridge.send({...route,right:a});
  x.bridge.send({...route,right:'FFFFFFFFFFFF'});
  assert.equal(x.sent.length,2);
  x.bridge.send(route);
  assert.equal(x.sent[2].right,b);
  x.ack({103:{...state,left:a,right:b},114:['左','右']});
  assert.deepEqual(x.m.names,['左','右']);
  x.bridge.send({op:'scan'}); x.ack({},'empty');
  assert.equal(x.m.speakers.length,0);
  assert.equal(x.m.scanned,true);
});
test('error, online transitions and teardown clear pending work and stale reports', t => {
  const x = start(t);
  x.ack({103:state},'busy');
  assert.match(x.m.notice,/正忙/);
  x.bridge.send({op:'pair'});
  x.events.online({deviceId:'dev',online:false});
  x.calls.at(-1).fail();
  x.ack({103:state});
  assert.equal(x.m.link,'offline');
  assert.equal(x.m.state,undefined);
  x.events.online({deviceId:'dev',online:true});
  assert.equal(x.sent.at(-1).op,'refresh');
  x.calls.at(-1).fail();
  assert.match(x.m.notice,/发送失败/);
  x.bridge.close();
  assert.deepEqual(x.events,{});
});

test('media remote requires an explicit live capability, tolerates legacy state and never fakes playback',t=>{
  const x=start(t);
  x.ack({103:{...state,bt:'connected'}});
  x.bridge.send({op:'play'});assert.equal(x.sent.length,1);
  assert.match(x.m.notice,/遥控/);
  x.report({103:{...state,rc:'true',bt:'connected'}});assert.equal(x.m.state,undefined);
  x.report({103:{...state,rc:true,bt:'connected'}});
  x.bridge.send({op:'play'});assert.equal(x.sent[1].op,'play');
  x.ack();assert.equal(x.m.state.bt,'connected');
  x.report({103:{...state,rc:true,bt:'playing',audio:'streaming'}});
  x.bridge.send({op:'pause'});x.ack({},'unsupported');assert.match(x.m.notice,/手机/);
  assert.equal(x.m.state.bt,'playing');
  x.report({103:{...state,rc:true,bt:'connected',audio:'testing'}});
  x.bridge.send({op:'prev'});assert.equal(x.sent.length,3);
});

test('quality telemetry is optional and malformed samples do not invalidate basic controls', t => {
  const x = start(t);
  const q = [2,44100,1334,235,8020,6,5,1,9,7];
  x.ack({103:{...state,q}});
  assert.deepEqual(x.m.state.q,q);
  for (const invalid of [undefined,null,{},'broken',q.slice(1),[3,...q.slice(1)],
    [1,-1,...q.slice(2)],[1,44000,...q.slice(2)],[...q.slice(0,-1),8],
    [...q.slice(0,4),1.2,...q.slice(5)]]) {
    x.report({103:{...state,q:invalid}});
    assert.equal(x.m.state.q,undefined);
    assert.equal(x.m.error,false);
  }
  x.bridge.send({op:'pair'});
  assert.equal(x.sent.at(-1).op,'pair');
});

test('only the explicit quality refresh includes the DP 103 selector', t => {
  const x=start(t);
  assert.deepEqual(Object.keys(x.sent[0]).sort(),['op','q']);
  x.ack({103:state});
  x.bridge.send({op:'refresh',quality:true});
  assert.deepEqual(x.sent[1],{q:x.sent[1].q,op:'refresh',quality:true});
  x.ack();
  x.bridge.send({op:'refresh'});
  assert.deepEqual(x.sent[2],{q:x.sent[2].q,op:'refresh'});
});

const distribution=[50,25,12.5,6.25,3.125,3.125];
function wire(id, seconds, { history=false, flags=history ? 0x27 : 0x23,
  bins=[32768,16384,8192,4096,2048,2048], minimum=65535, codec=2, rate=4 }={}) {
  const b = Buffer.alloc(history ? 54 : 36);
  b[0] = flags;
  b.writeUInt32BE(id, 1);
  b.writeUIntBE(seconds, 5, 3);
  [5123,65535,2,3,4,5,1367,minimum].forEach((n,i) => b.writeUInt16BE(n,8+2*i));
  bins.forEach((n,i) => b.writeUInt16BE(n,24+2*i));
  if (history) {
    b.writeUInt32BE(0xfedcba98,36);
    b.writeUInt32BE(0x80000001,40);
    [513,350,15,900].forEach((n,i) => b.writeUInt16BE(n,44+2*i));
    b[52] = codec;
    b[53] = rate;
  }
  return b.toString('base64url');
}
const summary = (id, seconds=100, options={}) => wire(id, seconds, { history:true, ...options });
function live(id, seconds, options) {
  return { ...state, bt:'playing', audio:'streaming', lost:3, x:wire(id,seconds,options),
    q:[1,44100,1444,450,seconds*125,11,10,2,99,4] };
}
function cache() {
  return { saves:0, load() { return this.text; }, save(s) { this.saves++; this.text=s; } };
}
function requestPage(x, page, n, h, fields={}) {
  x.bridge.send({op:'history',page});
  const command = x.sent.at(-1);
  assert.equal(command.op,'history');
  assert.equal(command.page,page);
  x.report({102:{q:command.q,result:'ok',page,n,h,...fields}});
}

test('versioned live stats use unsigned big-endian fields and leave legacy controls intact', t => {
  const x = start(t);
  const id=0xf1234567, seconds=0x010203;
  const sample = live(id,seconds);
  x.ack({103:sample});
  const {at,...s}=x.m.state.stats;
  assert.ok(at>0);
  assert.equal(sample.x.length,48);
  assert.deepEqual(s,{id,seconds,dual:true,bands:distribution,
    maxUs:51230,rounds:65535,misses:2,unmatched:3,over:4,busy:5,avgKbps:1367,minBuffer:-1,
    sent:seconds*125,lost:3,requests:11,resent:10,gaps:2,late:99,codec:1,rate:44100,ended:false,
    points:[{seconds,kbps:1444,buffer:450,rssi:-61,lost:3,gaps:2,requests:11}]});
  for (const raw of [null, [], undefined, sample.x+'=', sample.x.slice(1), '/'+sample.x.slice(1),
    wire(0,0), wire(10,0,{flags:0x28}), wire(10,0,{flags:0x13}), sample.x.slice(0,40), summary(1)]) {
    x.report({103:{...sample,x:raw,stats:{id:44}}});
    assert.equal(x.m.state.stats,undefined);
    assert.deepEqual(x.m.state.q,sample.q);
    assert.equal(x.m.error,false);
  }
  x.report({103:{...sample,q:undefined}});
  assert.equal(x.m.state.stats,undefined);
  assert.equal(x.m.history.length,1);
  x.report({103:{...live(7,5),audio:'testing'}});
  assert.equal(x.m.state.stats,undefined);
  assert.equal(x.m.history.length,1);
  x.report({103:live(8,0,{flags:0x20,minimum:0})});
  assert.equal(x.m.state.stats.minBuffer,0);
  assert.equal(x.m.state.stats.dual,false);
  assert.deepEqual(x.m.state.stats.bands,[]);
});

test('whole-session shares survive restart, late reports and offline transitions without averaging', t => {
  const store=cache(), x=start(t,'dev',store);
  x.ack({103:live(11,0,{bins:[65535]})});
  const first=x.m.history[0];
  assert.deepEqual(first.bands,[100,0,0,0,0,0]);
  x.report({103:live(11,300)});
  x.report({103:live(11,300)});
  x.report({103:live(11,1,{bins:[65535]})});
  assert.equal(store.saves,2);
  assert.deepEqual(x.m.state.stats.bands,distribution);
  assert.deepEqual(x.m.history[0].bands,distribution);
  assert.deepEqual(x.m.history[0].points.map(p=>p.seconds),[0,300]);
  assert.equal(first.points.length,1);
  x.events.online({deviceId:'dev',online:false});
  x.report({103:live(44,1)});
  assert.equal(x.m.history[0].id,11);
  assert.equal(x.m.state,undefined);
  x.bridge.close();
  const y=start(t,'dev',store);
  assert.deepEqual(y.m.history,x.m.history);
  y.ack({103:live(11,600,{bins:[65534,0,0,0,0,1]})});
  const bands=y.m.history[0].bands;
  assert.equal(bands[5],100/65535);
  assert.ok(Math.abs(bands.reduce((a,b)=>a+b)-100)<1e-10);
  assert.equal(y.m.history[0].at,first.at);
  y.report({103:state});
  assert.ok(y.m.history[0].ended);
  y.report({103:live(11,500)});
  assert.equal(y.m.state.audio,'idle');
  y.report({103:live(12,0)});
  y.report({103:live(13,1)});
  y.report({103:live(12,3)});
  assert.deepEqual(y.m.history.map(s=>[s.id,s.ended]),[[13,false],[12,true],[11,true]]);
  assert.equal(y.m.state.stats.id,13);
});

function final(id,seconds,audio='idle',bins=[65535]) {
  return {...live(id,seconds,{flags:0x27,bins}),bt:'connected',audio};
}
test('final DP 103 replaces totals but adds no trend point, including short sessions and repeated reports',t=>{
  const store=cache(), x=start(t,'dev',store);
  x.ack({103:live(7,300)});
  const first=x.m.history[0];
  x.report({103:final(7,330)});
  assert.equal(x.m.state.audio,'idle');
  assert.equal(x.m.state.stats,undefined);
  assert.equal(x.m.history[0].ended,true);
  assert.equal(x.m.history[0].seconds,330);
  assert.equal(x.m.history[0].sent,330*125);
  assert.equal(x.m.history[0].at,first.at);
  assert.deepEqual(x.m.history[0].points,first.points);
  assert.deepEqual(x.m.history[0].bands,[100,0,0,0,0,0]);
  x.report({103:final(7,330)});
  x.report({103:final(7,315)});
  x.report({103:live(7,320)});
  assert.equal(store.saves,2);
  assert.equal(x.m.history[0].seconds,330);
  assert.equal(x.m.state.audio,'idle');
  for (const [id,audio] of [[8,'connecting'],[9,'error'],[10,'idle']]) {
    x.report({103:final(id,4,audio)});
    assert.equal(x.m.state.audio,audio);
    assert.equal(x.m.history[0].id,id);
    assert.equal(x.m.history[0].ended,true);
    assert.equal(x.m.history[0].at,0);
    assert.deepEqual(x.m.history[0].points,[]);
  }
  assert.deepEqual(start(t,'dev',store).m.history,x.m.history);
});
test('a delayed final summary does not end, reorder or overwrite a newer live stream',t=>{
  const x=start(t);
  x.ack({103:live(41,300)});
  x.report({103:live(42,15)});
  x.report({103:final(41,355,'error')});
  x.report({103:final(41,355,'error')});
  assert.equal(x.m.state.stats.id,42);
  assert.deepEqual(x.m.history.map(s=>[s.id,s.ended,s.seconds]),[[42,false,15],[41,true,355]]);
  assert.deepEqual(x.m.history[1].points.map(p=>p.seconds),[300]);
  x.report({103:final(43,2)});
  assert.equal(x.m.state.stats.id,42);
  assert.deepEqual(x.m.history.map(s=>s.id),[42,43,41]);
  x.report({103:state});
  x.report({103:final(42,60)});
  assert.equal(x.m.history[0].seconds,60);
  assert.equal(x.m.history[0].ended,true);
});

test('only numeric, bounded observations persist to the device-specific cache', t => {
  const store=cache(), x=start(t,'speaker-a',store);
  x.ack({103:{...live(1,0),left:a},104:[[b,'private phone',true]],114:['private room','']});
  for (let id=2;id<=33;id++) x.report({103:{...live(id,0),left:a,extra:'private'}});
  for (let i=1;i<=65;i++) x.report({103:live(33,i)});
  x.report({103:live(44,2)},'speaker-b');
  assert.equal(x.m.history.length,30);
  assert.equal(x.m.history.at(-1).id,4);
  assert.equal(x.m.history[0].points.length,60);
  assert.equal(x.m.history[0].points[0].seconds,6);
  assert.equal(x.m.historyLocal,true);
  assert.ok(JSON.parse(store.text).flat(Infinity).every(Number.isFinite));
  assert.equal(JSON.parse(store.text)[0],2);
  assert.doesNotMatch(store.text,/private|speaker-a|111111111111|ABCDEF123456/);
  assert.deepEqual(start(t,'speaker-a',store).m.history,x.m.history);
  assert.deepEqual(start(t,'speaker-b',cache()).m.history,[]);
  x.events.online({deviceId:'speaker-a',online:false});
  x.bridge.clearHistory();
  assert.deepEqual(x.m.history,[]);
  assert.deepEqual(start(t,'speaker-a',store).m.history,[]);
  assert.equal(x.sent.length,1);
});

test('cache schema rejects older releases and malformed packet distributions',t=>{
  const store=cache(), x=start(t,'dev',store);
  x.ack({103:live(1,25)});
  const [,row]=JSON.parse(store.text);
  const restored = data => start(t,'dev',{load:()=>JSON.stringify(data)}).m.history;
  assert.deepEqual(restored([1,[],row]),[]);
  for (const invalid of [[100],Array(12).fill(1),[101,0,0,0,0,-1],Array(6).fill(10)]) {
    row[3]=invalid;
    assert.deepEqual(restored([2,row]),[]);
  }
});

test('history sync merges private local observations with device stats and paginates completed sessions', t => {
  const x=start(t);
  x.ack({103:live(3,5,{bins:[65535]})});
  const {at,points}=x.m.history[0];
  x.report({103:live(4,0)});
  assert.equal(x.m.historyPage,-1);
  requestPage(x,0,4,[summary(3),summary(2)]);
  assert.equal(x.m.historyPage,0);
  assert.equal(x.m.historyPages,2);
  const s=x.m.history[1];
  assert.equal(s.at,at);
  assert.deepEqual(s.points,points);
  assert.equal(summary(3).length,72);
  assert.deepEqual(s.bands,distribution);
  assert.deepEqual([s.sent,s.lost,s.requests,s.resent,s.gaps,s.late,s.codec,s.rate,s.ended],
    [0xfedcba98,0x80000001,513,350,15,900,2,48000,true]);
  requestPage(x,1,4,[summary(1),summary(8,10,{codec:1,rate:1})]);
  assert.equal(x.m.historyPage,1);
  assert.equal(x.m.history[4].at,0);
  assert.equal(x.m.history[4].rate,16000);
  assert.deepEqual(x.m.history[4].points,[]);
  requestPage(x,0,4,[summary(3),summary(2)]);
  assert.deepEqual(x.m.history.map(s=>s.id),[4,3,2,1,8]);
  requestPage(x,0,0,[]);
  assert.equal(x.m.historyPages,0);
  assert.equal(x.m.history.length,5);
});

test('archive holds twelve summaries across six two-record pages and handles a partial final page',t=>{
  const x=start(t);
  x.ack({103:state});
  for (let page=0;page<6;page++) {
    requestPage(x,page,12,[summary(12-2*page),summary(11-2*page)]);
    assert.equal(x.m.historyPages,6);
    assert.equal(x.m.historyPage,page);
    assert.equal(x.m.history.length,2*(page+1));
  }
  assert.deepEqual(x.m.history.map(s=>s.id),Array.from({length:12},(_,i)=>12-i));
  requestPage(x,5,11,[summary(2)]);
  assert.equal(x.m.error,false);
  assert.equal(x.m.history.length,12);
});

test('only complete matching history acknowledgements update the cache, clear cancels in-flight reads',t=>{
  const x=start(t,'dev',cache());
  x.ack({103:live(1,15)});
  for (const page of [-1,1.5,6,'0']) x.bridge.send({op:'history',page});
  assert.equal(x.sent.length,1);
  const h=[summary(2)];
  for(const fields of [{page:1},{n:13},{n:2},{h:'bad'},{n:3,h:[...h,summary(3),summary(4)]},
    {h:[summary(2,10,{flags:0x20})]}, {h:[summary(2,10,{flags:0x17})]}, {h:[summary(2,10,{codec:0})]},
    {h:[summary(2,10,{rate:5})]}, {h:[wire(2,5)]},{n:2,h:[...h,...h]}]) {
    requestPage(x,0,1,h,fields);
    assert.equal(x.m.error,true);
    assert.equal(x.m.historyPage,-1);
    assert.equal(x.m.history.length,1);
  }
  requestPage(x,0,1,h,{q:'wrong'});
  assert.equal(x.m.pending,'history');
  x.bridge.clearHistory();
  assert.equal(x.m.pending,'');
  x.report({102:{q:x.sent.at(-1).q,result:'ok',h,n:1,page:0}});
  assert.deepEqual(x.m.history,[]);
  assert.deepEqual(x.m.state.stats.points,[]);
});

test('missing, unavailable or corrupt storage does not disrupt live metrics or controls',t=>{
  for (const storage of [undefined,{load(){throw Error();},save(){throw Error();}},
    {load(){return '[1,[],["bad"]]';},save(){throw Error();}}]) {
    const x=start(t,'dev',storage);
    assert.deepEqual(x.m.history,[]);
    x.ack({103:live(5,0)});
    assert.equal(x.m.historyLocal,false);
    assert.equal(x.m.history[0].id,5);
    assert.equal(x.m.error,false);
    x.bridge.send({op:'refresh'});
    assert.equal(x.sent.length,2);
  }
});

test('history can be read without a live state and a failed local deletion stays retryable', t => {
  const store=cache(), x=start(t,'dev',store);
  x.ack();
  assert.equal(x.m.state,undefined);
  requestPage(x,0,1,[summary(2)]);
  const saved=store.save;
  store.save=()=>{throw Error();};
  x.bridge.clearHistory();
  assert.equal(x.m.history[0].id,2);
  assert.equal(x.m.historyLocal,false);
  assert.equal(x.m.error,true);
  assert.match(x.m.notice,/未能清空/);
  store.save=saved;
  x.bridge.clearHistory();
  assert.equal(x.m.historyLocal,true);
  assert.deepEqual(x.m.history,[]);
  assert.equal(x.m.error,false);
  assert.equal(x.sent.length,2);
});
