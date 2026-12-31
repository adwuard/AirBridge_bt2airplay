const assert = require('node:assert/strict');
const { test } = require('node:test');
const compile = require('../tools/compile.cjs');
require.extensions['.ts'] = (mod, filename) => mod._compile(compile(filename), filename);
const { Bridge } = require('../src/devices/bridge.ts');
const { deviceSchema } = require('../src/devices/schema.ts');

const state = { bt: 'idle', audio: 'idle', auto: true, pair: 0, code: 0,
  left: '', right: '', rssi: -61, lost: 0 };
const a = '111111111111', b = 'ABCDEF123456';
function start(t, id = 'dev') {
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
  const bridge = new Bridge(kit, id, m => { model = m; });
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
