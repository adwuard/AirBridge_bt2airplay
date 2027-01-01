const { test } = require('node:test');
const assert = require('node:assert/strict');
const React = require('react');
const { create, act } = require('react-test-renderer');
const { page } = require('../tools/bundle.cjs');
const demo = require('../tools/mock.cjs');

function mount(t,setup) {
  const tasks = [], commands = [];
  const kit = demo(fn => tasks.push(fn));
  kit.getSystemInfoSync = () => ({ language:'zh-CN' });
  if (setup) setup(kit);
  const publish = kit.device.publishDpsBase;
  kit.device.publishDpsBase = opt => { commands.push(JSON.parse(opt.dps[101])); publish(opt); };
  let confirm;
  kit.showModal = opt => { confirm = opt.success; };
  let app;
  act(() => { app = create(React.createElement(page(kit,React))); });
  t.after(() => { act(() => { app.unmount(); }); });
  const run = () => act(() => {assert.ok(tasks.length, 'no pending simulation');tasks.shift()();});
  const has = name => app.root.findAll(n => n.type==='div' && (n.props.className || '').split(' ').includes(name)).length;
  const click = (label, idx = 0) => act(() => {
    const hits = app.root.findAll(n => n.type === 'div' && n.props.onClick && (n.props['aria-label']
      ? n.props['aria-label'] === label : n.findAllByType('span').some(span => span.children.join('') === label)));
    const element = hits[idx < 0 ? hits.length + idx : idx];
    assert.ok(element,'missing button ' + label);
    element.props.onClick();
  });
  const text = () => app.root.findAllByType('span').map(n=>n.children.join('')).join('|');
  if (tasks.length) run();
  return {commands,kit,app,run,click,text,has,last:()=>commands.at(-1),ok:value=>act(()=>{confirm({confirm:value});})};
}

test('phone management, priority, removal confirmation, pairing and auto reconnect', t => {
  const p = mount(t);
  assert.match(p.text(),/我的 iPhone/);
  assert.doesNotMatch(p.text(),/0B0000000001/);
  p.click('蓝牙手机');
  p.click('开启配对');
  assert.equal(p.commands.length,1);
  p.click('断开');p.run();
  p.click('连接',1);p.run();
  p.click('设为优先');p.run();
  p.click('忘记此手机');p.ok(false);
  assert.equal(p.last().op,'prefer');
  p.click('忘记此手机');p.ok(true);p.run();
  assert.doesNotMatch(p.text(),/工作手机/);
  p.click('开启配对');p.run();
  assert.match(p.text(),/等待手机配对/);
  p.run();
  assert.match(p.text(),/新手机/);
  p.click('自动回连');p.run();
  assert.equal(p.last().on,false);
  p.click('返回');assert.match(p.text(),/新手机/);
});
test('left/right illustrations, swap on report, dual to single and back, test and stop', t => {
  const p = mount(t);
  assert.equal(p.has('speaker'),2);
  p.click('切换设备视角');
  assert.equal(p.commands.length,1);
  p.click('互换左右');assert.equal(p.has('crossing'),0);
  p.run();assert.equal(p.has('crossing'),2);
  assert.ok(p.text().indexOf('客厅窗边') > p.text().indexOf('客厅书架'));
  p.click('左声道');assert.equal(p.last().op,'scan');p.run();
  p.click('单音箱',-1);
  p.click('卧室音箱');assert.equal(p.has('speaker'),1);
  p.click('保存音箱');p.run();
  assert.equal(p.last().right,'');assert.equal(p.last().left,'0A0000000003');
  p.click('双声道');p.click('双音箱',-1);p.click('客厅窗边');p.click('保存音箱');p.run();
  assert.equal(p.last().right,'0A0000000001');assert.equal(p.last().left,'0A0000000003');
  p.click('右声道');p.click('客厅书架');p.click('取消调整');
  assert.doesNotMatch(p.text(),/客厅书架/);
  p.click('声道测试');p.ok(false);assert.equal(p.last().op,'route');
  p.click('声道测试');p.ok(true);p.run();
  assert.match(p.text(),/声道测试中/);
  p.click('播放');assert.equal(p.last().op,'channels');
  p.click('停止测试'); assert.equal(p.last().op,'stop');
  p.run();p.run();
  act(()=>{p.kit.simulation.disconnect();});assert.match(p.text(),/离线/);
  act(()=>{p.kit.simulation.disconnect();});p.run();
  p.kit.simulation.fail();p.click('设备信息');p.click('刷新');p.run();assert.match(p.text(),/操作失败/);
});
test('media keys use AVRCP, respect pending DP, testing and playing interlocks', t => {
  const p=mount(t);
  p.click('播放');p.click('下一首');assert.equal(p.last().op,'play');p.run();
  assert.equal(p.has('flowing'),2);
  p.click('互换左右');assert.equal(p.last().op,'play');
  p.click('下一首');assert.equal(p.last().op,'next');p.run();
  p.click('上一首');assert.equal(p.last().op,'prev');p.run();
  p.click('右声道');assert.equal(p.last().op,'prev');assert.match(p.text(),/先暂停/);
  p.click('暂停手机');assert.equal(p.last().op,'pause');p.run();
  p.click('关闭');assert.equal(p.has('flowing'),0);
  p.click('播放');p.run();p.click('停止转发');p.run();
  assert.match(p.text(),/转发已停止/);
  p.click('暂停');assert.equal(p.last().op,'pause');p.run();
  p.click('蓝牙手机');p.click('断开');p.run();p.click('返回');
  p.click('播放');p.click('上一首');assert.equal(p.last().op,'disconnect');
});
test('hardware guide works unbound without commands and covers all six parts and chapters', t => {
  const p=mount(t,kit=>{kit.getLaunchOptionsSync=()=>({query:{}});});
  assert.match(p.text(),/先添加/);
  p.click('使用指南');assert.match(p.text(),/白色小键/);
  for (const part of ['红键','屏幕','灯条','天线','USB-C','RESET']) {
    p.click('定位'+part); assert.equal(p.has('picked'),1);
    assert.equal(p.app.root.find(n=>n.type==='div' && n.props.className==='press btn tag chosen').props['aria-label'],part);
  }
  p.click('认识设备');
  for(const title of ['涂鸦配网与换网','连接蓝牙手机','设置 AirPlay 音箱','屏幕、按键与灯色','读懂音频质量','常见问题']) {
    p.click('下一节');assert.ok(p.text().includes(title));
    if(title==='涂鸦配网与换网') {
      p.click('切换屏幕示例');assert.match(p.text(),/示例地址/);
      p.click('未授权');assert.match(p.text(),/重启无法解决/);
    }
    if(title==='读懂音频质量') {
      p.click('统计');assert.match(p.text(),/3200 包/);
      p.click('分布');assert.match(p.text(),/图中的 8 MS 是档位上限/);
      p.click('切换屏幕示例');assert.match(p.text(),/LOSS/);
    }
    if(title==='屏幕、按键与灯色') {
      p.click('配对');assert.match(p.text(),/倒计时结束前/);
      p.click('转发');assert.match(p.text(),/采样率/);
    }
  }
  p.click('返回目录');p.click('返回');assert.match(p.text(),/未绑定/);
  assert.equal(p.commands.length,0);
});
test('QoS tutorial opens the quality panel without a DP request', t => {
  const p=mount(t);
  const count=p.commands.length;
  p.click('使用指南');p.click('读懂音频质量');p.click('查看音频质量');
  assert.match(p.text(),/趋势/);assert.match(p.text(),/历史/);
  assert.equal(p.commands.length,count);
});
test('saved selection survives failures and drafts clear after losing the device', t=>{
  const p=mount(t);
  p.click('右声道');p.run();p.click('卧室音箱');
  p.kit.simulation.fail();p.click('保存音箱');p.run();
  assert.match(p.text(),/操作失败/);assert.match(p.text(),/保存音箱/);
  p.click('取消调整');assert.match(p.text(),/客厅书架/);
  p.click('使用指南');p.click('设置 AirPlay 音箱');p.click('选择音箱');
  assert.equal(p.has('sheet'),1);
  act(()=>{p.kit.simulation.disconnect();});
  assert.equal(p.has('sheet'),0);assert.equal(p.has('speaker'),0);
  p.click('使用指南');p.click('红键');assert.match(p.text(),/0\.8 秒/);
});

test('quality page shows configured vs active channels, codec, session totals and explicit refresh only', t => {
  const p = mount(t);
  p.click('音频质量');
  assert.match(p.text(),/等待播放/);
  assert.match(p.text(),/我的 iPhone.*客厅窗边.*左声道.*已配置.*客厅书架.*右声道.*已配置/);
  assert.match(p.text(),/OLED.*网络/);
  assert.doesNotMatch(p.text(),/发送中|kbps|ALAC|L16|0A0000000001/);
  assert.equal(p.commands.length,1);
  act(()=>{p.kit.simulation.play();});
  assert.match(p.text(),/传输平稳.*本次同步区间.*每 5 分钟上报.*结束时补报一次/);
  assert.match(p.text(),/SBC · 48 kHz.*发送中.*发送中/);
  assert.match(p.text(),/ALAC.*双路总净码率.*1376 kbps.*1184 ms/);
  p.click('展开传输统计');
  assert.match(p.text(),/3520 包.*请求补发.*6 包.*成功补发.*5 包.*最大迟发.*9 ms/);
  p.click('收起传输统计');
  assert.equal(p.commands.length,1);
  p.click('刷新');p.click('刷新');
  assert.equal(p.commands.length,2);
  p.run();
  p.click('查看右声道音箱');
  assert.match(p.text(),/先暂停/);
  p.click('关闭');p.click('音频质量');
  act(()=>{p.kit.simulation.disconnect();});
  assert.match(p.text(),/设备已离线/);
  assert.doesNotMatch(p.text(),/iPhone|ALAC|客厅/);
  act(()=>{p.kit.simulation.disconnect();});p.run();
  p.click('管理蓝牙手机');assert.match(p.text(),/自动回连/);
});

test('quality flags locate simultaneous faults and clear separately from old session totals', t => {
  let push;
  const p = mount(t, kit=>{
    const listen = kit.device.onDpDataChange;
    kit.device.onDpDataChange = handler => listen(event=>{
      const state = JSON.parse(event.dps[103]);
      push = update=>act(()=>{handler({deviceId:event.deviceId,dps:{103:JSON.stringify({...state,...update})}});});
      handler(event);
    });
  });
  p.click('播放');p.run();
  const sample = flags=>({q:[2,44100,1200,95,3000,7,4,1,26,flags],lost:2,x:undefined});
  push(sample(2));assert.match(p.text(),/输入欠载/);
  p.click('音频质量');
  assert.match(p.text(),/手机靠近.*SBC · 44.1 kHz/);
  push(sample(1));assert.match(p.text(),/发送丢包.*移近路由器/);
  push(sample(4));assert.match(p.text(),/音箱请求补发.*Wi-Fi 覆盖/);
  push(sample(7));assert.match(p.text(),/输入与输出波动.*手机靠近.*移近路由器.*Wi-Fi 覆盖/);
  push(sample(0));assert.match(p.text(),/传输平稳/);
  p.click('展开传输统计');assert.match(p.text(),/未发出.*2 包/);
  push({...sample(0),rssi:-81});assert.match(p.text(),/Wi-Fi 信号弱/);
  push({q:undefined,lost:3});assert.match(p.text(),/基础状态.*原包未发出.*3 包/);
  assert.doesNotMatch(p.text(),/ALAC|kbps|平稳|本次同步区间/);
  push({audio:'error',code:-3});assert.match(p.text(),/播放异常.*错误码 -3/);
  push({audio:'idle',bt:'connected',right:''});assert.match(p.text(),/单音箱.*双声道.*已配置/);
  assert.doesNotMatch(p.text(),/右声道|发送中|传输平稳/);
  assert.equal(p.commands.length,2);
});

test('channel test uses the local source, quality never claims live Bluetooth input', t => {
  const p = mount(t);
  p.click('声道测试');p.ok(true);p.run();p.click('音频质量');
  assert.match(p.text(),/声道测试.*测试时停用.*本机测试音.*L16/);
  assert.doesNotMatch(p.text(),/SBC ·/);
  p.run();assert.match(p.text(),/已配置/);
  p.click('返回');assert.match(p.text(),/AirBridge/);
});

// Inject numeric wire samples through the same observer as real reports.
// Use a known pattern so a fabricated chart or a stale session fails the test.
function qualityPanel(t) {
  let emit;
  const p=mount(t,kit=>{
    const listen=kit.device.onDpDataChange;
    kit.device.onDpDataChange=handler=>listen(event=>{
      const state=JSON.parse(event.dps[103]);
      emit=update=>act(()=>handler({deviceId:event.deviceId,
        dps:{103:JSON.stringify({...state,bt:'playing',audio:'streaming',...update})}}));
      handler(event);
    });
  });
  const report=({seconds=0,sent=980,lost=20,rssi=-63,kbps=1220,buffer=930,
    minBuffer=0,dual=true,buckets=[70,20,6,2,1,1],id=73,ended=false}={})=>{
    const x=Buffer.alloc(36);
    x[0]=0x20 | (dual?1:0) | (buckets.length?2:0) | (ended?4:0);
    x.writeUInt32BE(id,1);x.writeUIntBE(seconds,5,3);
    [932,4,1,2,3,7,1155,minBuffer].forEach((v,i)=>x.writeUInt16BE(v,8+2*i));
    buckets.forEach((n,i)=>x.writeUInt16BE(Math.round(n*65535/100),24+2*i));
    emit({rssi,lost,q:[dual?2:1,44100,kbps,buffer,sent,5,4,1,15,0],x:x.toString('base64url'),
      ...(dual?{}:{right:''}),...(ended?{bt:'connected',audio:'idle'}:{})});
  };
  p.click('音频质量');
  return {...p,report};
}

test('six lateness buckets are selectable, cover the upper tail and show approximate P95', t=>{
  const p=qualityPanel(t);
  p.report();
  assert.equal(p.has('band'),6);
  assert.equal(p.has('lateBand'),3);
  assert.equal(p.has('rule'),5);
  assert.match(p.text(),/原包迟发分布.*P95 约在 4–8 ms 档.*≥8 ms 约占 4%/);
  assert.match(p.text(),/无法推算网络往返时间或音箱出声延迟/);
  assert.doesNotMatch(p.text(),/频谱|频段|最近 5 秒|时间轴/);
  const heights=()=>p.app.root.findAll(n=>n.type==='div' && n.props.className==='column').map(n=>n.props.style.height);
  assert.ok(Math.abs(parseFloat(heights()[0])-70)<.01);
  p.click('迟发 0–2 ms，约 70%');assert.match(p.text(),/迟发 0–2 ms.*约占 70%/);
  p.click('迟发 ≥32 ms，约 1%');assert.match(p.text(),/迟发 ≥32 ms.*约占 1%/);
  p.click('展开传输统计');
  assert.match(p.text(),/发送失败率.*2\.00%.*平均净码率.*1155 kbps.*最低缓冲.*0 ms/);
  assert.match(p.text(),/双路最大发包间隔.*9\.32 ms.*7\.98 ms.*3 对.*仅一侧发出.*2 对/);
  assert.match(p.text(),/无法据此判断音箱的出声时间差/);
  p.report({seconds:300,buckets:[100,0,0,0,0,0],minBuffer:65535});
  assert.match(p.text(),/最低缓冲\|—/);assert.equal(heights()[5],'0%');
  p.report({id:74,buckets:[],dual:false,sent:0,lost:0});
  assert.equal(p.has('band'),0);assert.match(p.text(),/暂无成功原包.*发送失败率\|—/);
  assert.doesNotMatch(p.text(),/双路最大发包间隔|7\.98 ms/);
  assert.equal(p.commands.length,1);
});

test('trend keeps the measured window, gaps and unknown RSSI separate from genuine zero',t=>{
  const p=qualityPanel(t);
  p.click('趋势');assert.match(p.text(),/暂无趋势数据/);
  for(let i=0;i<12;i++) p.report({seconds:i*300,kbps:1000+i,lost:0});
  p.report({seconds:3900,kbps:1321,rssi:0,buffer:0,lost:1});
  assert.equal(p.has('sample'),12);assert.equal(p.has('sampleGap'),1);
  assert.match(p.text(),/13 个采样点.*1321 kbps/);
  p.click('55:00，1011 kbps');assert.match(p.text(),/输出净码率.*55:00.*1011 kbps/);
  p.click('丢包');assert.match(p.text(),/累计未发出的原包.*0 包/);
  p.click('1:05:00，1 包');p.click('缓冲');assert.match(p.text(),/输入缓冲.*0 ms/);
  p.click('RSSI');assert.match(p.text(),/未采到/);assert.doesNotMatch(p.text(),/0 dBm/);
  assert.equal(p.app.root.findAllByType('span').filter(n=>n.props.className==='sampleMissing').length,1);
  p.click('较早');assert.equal(p.has('sample'),1);assert.match(p.text(),/-63 dBm/);
  p.click('较新');p.click('码率');assert.match(p.text(),/1321 kbps/);
  act(()=>{p.kit.simulation.disconnect();});
  assert.match(p.text(),/设备已离线.*1321 kbps/);assert.doesNotMatch(p.text(),/本次转发/);
  p.click('概览');assert.match(p.text(),/设备已离线/);assert.equal(p.has('band'),0);
  p.click('历史');p.click('同步设备记录');assert.equal(p.commands.length,1);
  p.click('查看记录 1');assert.match(p.text(),/本机 · .*原包迟发分布.*1321 kbps/);
});

test('chart thresholds, stable tick spacing, wide labels and new losses',t=>{
  const p=qualityPanel(t);
  p.report({seconds:0,lost:0,kbps:1000,buffer:600,rssi:-74});
  p.report({seconds:300,lost:1,kbps:1500,buffer:300,rssi:-75});
  p.report({seconds:600,lost:1,kbps:2000,buffer:299,rssi:-85});
  assert.equal(p.has('delayDivider'),1);
  p.click('趋势');
  const ticks=()=>p.app.root.findAll(n=>n.type==='span' && n.props.className==='tickLabel').map(n=>n.children.join(''));
  assert.deepEqual(ticks(),['2000','1500','1000','500','0']);
  assert.match(p.text(),/采样均值 1500 kbps/);
  assert.equal(p.has('referenceLine'),1);
  p.click('缓冲');
  assert.equal(p.has('watch'),1);assert.equal(p.has('severe'),1);
  assert.equal(p.has('referenceLine'),2);assert.match(p.text(),/缓冲偏低/);
  p.click('RSSI');assert.equal(p.has('watch'),1);assert.equal(p.has('severe'),1);
  assert.match(p.text(),/信号很弱/);
  p.click('丢包');assert.equal(p.has('severe'),1);assert.match(p.text(),/新增 0 包/);
  p.click('05:00，1 包');assert.match(p.text(),/新增 1 包/);
  p.click('码率');
  for(let i=3;i<15;i++) p.report({seconds:i*300,kbps:98765,lost:1});
  const large=ticks();
  assert.equal(new Set(large).size,5);assert.ok(large.every(s=>s.length<=6));
  p.click('较早');assert.deepEqual(ticks(),large);
  assert.equal(p.commands.length,1);
});

test('history keeps the latest cumulative distribution and clears local records only after confirmation',t=>{
  const p=qualityPanel(t);
  p.report({buckets:[100,0,0,0,0,0]});p.report({buckets:[10,0,0,0,0,90],seconds:300,sent:9800});
  assert.equal(p.has('band'),6);
  p.click('迟发 ≥32 ms，约 90%');assert.match(p.text(),/约占 90%/);
  p.click('历史');p.click('查看记录 1');
  assert.match(p.text(),/本机 · .*原包迟发分布.*P95 约在 ≥32 ms 档.*约占 90%/);
  assert.equal(p.has('sample'),2);
  p.click('清空本机');p.ok(false);assert.equal(p.has('sessionHeader'),1);
  p.click('清空本机');p.ok(true);assert.match(p.text(),/暂无转发记录/);
  assert.equal(p.has('sessionHeader'),0);assert.equal(p.commands.length,1);
  p.click('趋势');assert.match(p.text(),/暂无趋势数据/);
});

test('device history is fetched explicitly by page and never synthesizes sample points',t=>{
  const p=mount(t);
  p.click('音频质量');p.click('历史');
  assert.match(p.text(),/暂无转发记录/);assert.equal(p.commands.length,1);
  p.click('同步设备记录');p.click('同步中');
  assert.equal(p.commands.length,2);assert.equal(p.last().op,'history');assert.equal(p.last().page,0);
  p.run();assert.equal(p.has('sessionHeader'),2);
  p.click('查看记录 1');assert.match(p.text(),/设备回填.*原包迟发分布.*没有逐次采样.*平均净码率/);
  assert.equal(p.has('band'),6);assert.equal(p.has('sample'),0);
  p.click('读取更早记录');assert.equal(p.last().page,1);p.run();
  assert.equal(p.has('sessionHeader'),4);
  p.click('读取更早记录');assert.equal(p.last().page,2);p.run();
  assert.equal(p.has('sessionHeader'),5);assert.doesNotMatch(p.text(),/读取更早记录/);
  p.click('清空本机');p.ok(true);assert.equal(p.has('sessionHeader'),0);
  p.click('同步设备记录');p.run();assert.equal(p.has('sessionHeader'),2);
});

test('final summary updates the histogram without creating a new trend reading',t=>{
  const p=qualityPanel(t);
  p.report({seconds:30});
  p.report({seconds:340,sent:78000});
  p.report({seconds:651,sent:144000});
  p.report({seconds:661,sent:147000,buckets:[80,10,4,6,0,0],ended:true});
  assert.equal(p.has('band'),0);
  p.click('历史');p.click('查看记录 1');
  assert.match(p.text(),/全程累计 · 11:01.*P95 约在 8–16 ms 档/);
  assert.equal(p.has('sample'),3);
  assert.equal(p.has('sampleGap'),1);
  assert.equal(p.commands.length,1);
});

test('English default and app locale override, foreground refresh without DP traffic', t => {
  let show, language = 'en-US';
  const p = mount(t, kit => {
    kit.getAppInfo = ({success}) => success({language});
    kit.onAppShow = cb => {show = cb;};
    kit.offAppShow = cb => {assert.equal(cb,show);};
  });
  assert.match(p.text(),/Audio quality/);
  assert.match(p.text(),/我的 iPhone/);
  p.click('Guide');
  assert.match(p.text(),/Meet AirBridge/);
  p.click('Wi-Fi setup');
  assert.match(p.text(),/eight seconds/);
  language = 'zh_Hans_CN';
  act(() => show());
  assert.match(p.text(),/涂鸦配网与换网/);
  language = 'de-DE';
  act(() => show());
  assert.match(p.text(),/Wi-Fi setup/);
  assert.deepEqual(p.commands.map(cmd=>cmd.op),['refresh']);
});

test('system fallback, unavailable SDK, dialogs and English statistics', t => {
  const p = mount(t, kit => {
    kit.getAppInfo = ({fail}) => fail({});
    kit.getSystemInfoSync = () => {throw Error('unsupported');};
  });
  p.click('Test channels'); p.ok(false);
  assert.deepEqual(p.commands.map(cmd=>cmd.op),['refresh']);
  act(()=>p.kit.simulation.trend());
  p.click('Audio quality');
  assert.match(p.text(),/Packet delay/);
  p.click('Trends'); p.click('Buffer');
  assert.match(p.text(),/Input buffer/);
  p.click('History'); assert.match(p.text(),/Sync history/);
  assert.deepEqual(p.commands.map(cmd=>cmd.op),['refresh']);
});

test('stale app language callbacks cannot overwrite a newer foreground result', t => {
  let show;
  const requests = [];
  const p = mount(t, kit => {
    kit.getAppInfo = options => requests.push(options);
    kit.onAppShow = cb => {show = cb;};
  });
  act(() => show());
  act(() => requests[1].success({language:'en'}));
  act(() => requests[0].success({language:'zh-CN'}));
  assert.match(p.text(),/Audio quality/);
  act(() => show());
  act(() => requests[2].fail({}));
  assert.match(p.text(),/音频质量/);
});
