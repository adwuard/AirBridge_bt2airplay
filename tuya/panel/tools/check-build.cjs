const fs = require('node:fs');
const assert = require('node:assert/strict');
const root = 'dist/tuya/';
const app = JSON.parse(fs.readFileSync(root + 'app.json', 'utf8'));
assert.deepEqual(app.pages, ['pages/home/index']);
const js = fs.readdirSync(root, { recursive: true })
  .filter(file => file.endsWith('.js')).map(file => fs.readFileSync(root + file, 'utf8')).join('\n');
for (const marker of ['publishDps', 'onDeviceOnlineStatusUpdate', 'onDpDataChange', 'getDeviceInfo', 'getLaunchOptionsSync']) {
  assert.ok(js.includes(marker), 'DeviceKit call missing: ' + marker);
}
for (const marker of ['airbridge-offline-demo', '0B0000000001', '0A0000000001', 'simulation.disconnect', 'window.confirm(']) {
  assert.ok(!js.includes(marker), 'Unexpected preview marker: ' + marker);
}
const assets = fs.readdirSync(root + '_assets');
const images = fs.readdirSync('src/art').filter(file => file.endsWith('.png'));
for (const name of images) {
  const file = assets.find(asset => asset.startsWith(name.slice(0,-4) + '-') && js.includes('/_assets/' + asset));
  assert.ok(file && fs.readFileSync(root + '_assets/' + file).equals(fs.readFileSync('src/art/' + name)),
    'Missing or stale image: ' + name);
}
console.log('Ray build verified: DeviceKit, ' + images.length + ' embedded assets, no preview fixtures.');
