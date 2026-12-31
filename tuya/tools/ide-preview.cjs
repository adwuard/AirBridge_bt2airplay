#!/usr/bin/env node
'use strict';

// Use the installed IDE's own project reader and runtime probe. No npx,
// extension install, project creation or product-binding commands.
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const root = path.resolve(__dirname, '..');
const app = path.join(root, 'source', 'miniapp');
const ext = path.resolve(process.env.TUYAOPEN_IDE_PATH ||
  path.join(os.homedir(), '.vscode', 'extensions', 'tuya.tuyaopen-1.3.2'));
const ide = file => path.join(ext, 'out', file);
const cli = ide('cli/cli.js');

function check(...args) {
  const raw = execFileSync(process.execPath, [cli, ...args, '--project-root', root, '--json'],
    { cwd: root, encoding: 'utf8', timeout: 20000 });
  const result = JSON.parse(raw);
  if (!result.ok) throw new Error('TuyaOpen 检查失败，' + args.join(' '));
  return result.data;
}

async function main() {
  const action = process.argv[2] || '--check';
  if (!['--serve', '--check'].includes(action) || process.argv.length > 3)
    throw new Error('用法 node tools/ide-preview.cjs [--check | --serve]');
  if (!fs.existsSync(cli))
    throw new Error('未找到 TuyaOpen 扩展。请将 TUYAOPEN_IDE_PATH 指向已安装的扩展目录。');
  if (!fs.existsSync(path.join(app, 'project.tuya.json')) ||
      fs.realpathSync(app) !== fs.realpathSync(path.join(root, 'panel')))
    throw new Error('请检查 source/miniapp 是否仍指向 ../panel，避免使用过期副本。');

  const info = check('project', 'info');
  if (!info.miniapp?.enabled || !info.miniapp?.scaffolded || info.miniapp.path !== 'source/miniapp')
    throw new Error('请检查 tuya/.tuyaopen/architecture.json 中的面板路径和启用状态。');
  check('miniapp', 'build', '--dry-run');
  check('miniapp', 'preview', '--dry-run');
  console.log(info.project.name + ' · TuyaOpen 工程和面板清单检查通过');

  const { resolvePreviewSchema } = require(ide('core/miniapp/templateSchema.js'));
  const { readEntryPagePath } = require(ide('core/miniapp/previewLaunchQuery.js'));
  const { schema, source } = resolvePreviewSchema({ appDir: app });
  const ids = schema?.schema.map(dp => Number(dp.id)) || [];
  if (source !== 'template' || ids.length !== 14 || ids.some((id, i) => id !== i + 101))
    throw new Error('扩展未从 src/devices/schema.ts 识别全部 14 个功能点。');
  const page = readEntryPagePath(app);
  const dist = path.join(app, 'dist', 'tuya');
  if (page !== 'pages/home/index' ||
      !['app.js', page + '.js'].every(file => fs.existsSync(path.join(dist, file))))
    throw new Error('缺少 Ray 产物。请运行 “AirBridge · 构建 Ray 面板” 任务。');
  console.log('已识别入口 ' + page + '，功能点 101–114');

  // A missing runtime would make the official CLI try to install it automatically.
  if (!require(ide('miniapp/nodeDetect.js')).findSystemNode())
    throw new Error('TuyaOpen 1.3.2 需要系统 PATH 中有 Node.js 22 或更高版本。');
  const runtime = await require(ide('miniapp/runtimeInstaller.js')).probeMiniappRuntimeReady(ext);
  if (!runtime || !fs.existsSync(path.join(ext, 'vendor/mothra/framework/cur/service.js')) ||
      !fs.existsSync(path.join(ext, 'media/miniapp-shims/ty-bridge.js')))
    throw new Error('当前扩展缺少本地预览运行时，未发起安装。可改用离线交互预览。');

  if (action === '--check') {
    console.log('已找到预览运行时。正在用本地模拟数据检查组件渲染和交互。');
    execFileSync(process.execPath, ['--test', 'tests/bridge.test.cjs', 'tests/page.test.cjs'],
      { cwd: app, stdio: 'inherit' });
    return;
  }
  console.log('请复制终端输出中 preview_url 的完整网址，按 Ctrl+C 停止。');
  console.log('通用模拟设备不会执行 AirBridge 指令。体验完整交互请使用离线交互预览。');
  // Let the CLI handle SIGINT and clean up its minipack process tree itself.
  process.env.npm_config_offline = 'true';
  process.argv = [process.execPath, cli, 'miniapp', 'preview', '--project-root', root,
    '--port', '5317', '--emit-url'];
  require(cli);
}
main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
