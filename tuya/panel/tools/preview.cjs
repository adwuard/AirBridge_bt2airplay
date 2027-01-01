// Self-contained, offline copy of the production React components with a simulated DeviceKit.
const fs = require('node:fs');
const path = require('node:path');
const { build } = require('./bundle.cjs');
const demo = require('./mock.cjs');
const read = file => fs.readFileSync(file, 'utf8');
const umd = pkg => read(path.join(path.dirname(require.resolve(pkg)), 'umd', pkg + '.production.min.js'));
const css = read('src/app.less').replace(/(-?[\d.]+)rpx/g, (_, n) => 'calc(' + Number(n) + ' * var(--u))');
const start = `<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; img-src data:">
<title>AirBridge AB04 · 离线交互预览</title>
<style>
html{--u:min(.133333333vw,.532px)}
body{margin:0;background:#dbdee4;color:#17191e;font:15px -apple-system,BlinkMacSystemFont,"PingFang SC",sans-serif;-webkit-tap-highlight-color:transparent}
main{margin:32px auto;max-width:399px;position:relative;border-radius:36px;overflow:clip;box-shadow:0 15px 70px #1f2b4220;background:#f4f5f7}
aside{position:fixed;left:calc(50% + 252px);top:55px;width:170px}
aside strong{display:block;letter-spacing:-.35px;font-size:16px;margin-bottom:7px}
aside span{display:block;font-size:13px;line-height:1.6;color:#525b69;margin-bottom:12px}
button{font:inherit;font-size:13px;border:0;border-radius:13px;color:#21252a;background:#ffffffb5;padding:10px 12px;margin:6px 5px 0 0;cursor:pointer}
.press,.shade,.toast{cursor:pointer;user-select:none}.press.disabled{cursor:default}img{pointer-events:none;object-fit:contain}
.press:focus-visible{outline:2px solid #304ddc;outline-offset:3px;border-radius:16px}
body:has(.modalOpen){overflow:hidden}
`;
const end = `
.overlay,.toast{max-width:399px;margin:auto}.shade{position:absolute}
.toast{margin:0;max-width:min(79vw,286px)}
@media(min-width:560px){
.screen,.main{min-height:clamp(692px,calc(100vh - 64px),830px)}
.overlay{top:min(32px,4vh);bottom:auto;height:min(calc(100vh - 64px),830px);border-radius:36px;overflow:hidden}
.sheet{max-height:96%}
}
@media(max-width:920px){
aside{width:auto;position:static;max-width:399px;margin:15px auto 34px;text-align:center}
aside strong,aside span{margin-bottom:3px}
}
@media(max-width:559px){
body{background:#f4f5f7}main{margin:0 auto;box-shadow:none;border-radius:0}aside{padding:20px 0;background:#e7e9ed;margin:0 auto}
.screen,.main{min-height:100svh}
}
</style>
<main id="page"></main>
<aside><strong>AB04　/　离线演示</strong><span>音箱不会发声。播放时每 5 分钟更新，结束时再上报一次，也可手动刷新。模拟趋势会生成 24 个采样点。</span>
<button id="play">模拟播放</button><button id="trend">模拟趋势</button><button id="loss">模拟丢包</button><button id="gap">模拟欠载</button><button id="toggle">模拟离线</button><button id="fail">下次操作失败</button></aside>
`;
const body = `
kit.pageScrollTo = () => window.scrollTo(0,0);
kit.View = ({onClick, children, ...props}) => React.createElement('div', {
  ...props, onClick, ...(onClick ? {role:'button',tabIndex:0,onKeyDown:e=>{
    if ((e.key === 'Enter' || e.key === ' ') && e.target===e.currentTarget) { e.preventDefault();onClick(); }
  }} : {})
},children);
kit.Image = ({mode, ...props}) => React.createElement('img', {...props,alt:''});
const registry = {'@ray-js/ray':kit,react:React};
function register(name,factory){const exports = {};factory(key=>registry[key],exports);registry[name]=exports}
%%MODULES%%
ReactDOM.render(React.createElement(registry.home.default), document.getElementById('page'));
document.getElementById('toggle').onclick = e => {e.target.textContent = kit.simulation.disconnect() ? '模拟离线':'恢复在线'};
for (const [id, flags] of [['play',0],['loss',1],['gap',2],['trend',0]]) {
  document.getElementById(id).onclick = () => {
    const ok = id === 'trend' ? kit.simulation.trend() : kit.simulation.play(flags);
    if (!ok) return alert('请先确保设备在线、已连接手机并结束声道测试。');
    if (id === 'play') return;
    document.querySelector('.qualityLink')?.click();
    const tab = id === 'trend' ? '趋势' : '概览';
    document.querySelector('.qualityTabs [aria-label="' + tab + '"]')?.click();
  };
}
document.getElementById('fail').onclick = () => {kit.simulation.fail(); alert('下一条设备指令将模拟失败。')};
</script></html>`;
const html = start + css + end + '<script>' + umd('react') + '</script><script>' + umd('react-dom') +
  '</script><script>const kit = (' + demo.toString() + ')(setTimeout, true);\n' + body.replace('%%MODULES%%', () => build());
fs.writeFileSync('preview.html',html);
console.log(path.resolve('preview.html'));
