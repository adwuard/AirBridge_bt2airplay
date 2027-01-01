// Exact same modules for the preview and React renderer tests. Never used by Ray.
const fs = require('node:fs');
const compile = require('./compile.cjs');
const files = {
  '../../i18n':'src/i18n.ts',
  '../../art':'src/art/index.ts',
  '../../devices/bridge':'src/devices/bridge.ts',
  '../../guide':'src/guide.ts',
  './controls':'src/pages/home/controls.tsx',
  './charts':'src/pages/home/charts.tsx',
  './quality':'src/pages/home/quality.tsx',
  './manual':'src/pages/home/manual.tsx',
  home:'src/pages/home/index.tsx',
};
function build() {
  const result = [];
  for (const name of fs.readdirSync('src/art').filter(s => s.endsWith('.png'))) {
    const url = 'data:image/png;base64,' + fs.readFileSync('src/art/' + name).toString('base64');
    result.push('registry["./' + name + '"]="' + url + '";');
  }
  for (const [key,file] of Object.entries(files)) {
    result.push('register(' + JSON.stringify(key) + ',function(require,exports){\n' + compile(file) + '\n});');
    if (key === '../../i18n') result.push("registry['./i18n'] = registry['../i18n'] = registry['../../i18n'];");
  }
  return result.join('\n');
}
let factory;
function page(kit,React) {
  if (!factory) factory = new Function('registry','register',build());
  const registry = { react:React, '@ray-js/ray':kit };
  factory(registry, (name,body) => {
    const exports = {};
    body(id => registry[id],exports);
    registry[name] = exports;
  });
  return registry.home.default;
}
module.exports = { build, page };
