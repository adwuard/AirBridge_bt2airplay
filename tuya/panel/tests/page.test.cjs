const { test } = require('node:test');
const assert = require('node:assert/strict');
const React = require('react');
const { create, act } = require('react-test-renderer');
const { page } = require('../tools/bundle.cjs');
const demo = require('../tools/mock.cjs');

function mount(t,setup) {
  const tasks = [], commands = [];
  const kit = demo(fn => tasks.push(fn));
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
  for(const title of ['涂鸦配网与换网','连接蓝牙手机','设置 AirPlay 音箱','屏幕、按键与灯色','常见问题']) {
    p.click('下一节');assert.ok(p.text().includes(title));
    if(title==='涂鸦配网与换网') {
      p.click('切换屏幕示例');assert.match(p.text(),/示例地址/);
      p.click('未授权');assert.match(p.text(),/重启无法解决/);
    }
    if(title==='屏幕、按键与灯色') {
      p.click('配对');assert.match(p.text(),/倒计时结束前/);
      p.click('转发');assert.match(p.text(),/采样率/);
    }
  }
  p.click('返回目录');p.click('返回');assert.match(p.text(),/未绑定/);
  assert.equal(p.commands.length,0);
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
  p.click('使用指南');p.click('红键');assert.match(p.text(),/按住 5 秒/);
});
