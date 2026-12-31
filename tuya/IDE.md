# 在 TuyaOpen IDE 打开 AirBridge 面板

[English setup](../docs/setup.md#tuya) · [面板源码与测试](panel/README.md)

在 VS Code 的「文件 → 打开文件夹」中选择 **`tuya/`**，单独打开一个窗口。TuyaOpen 1.3.2 从第一个工作区目录的 `.tuyaopen/project.json` 识别工程，从 `source/miniapp/project.tuya.json` 定位面板。`source/miniapp` 是指向 `../panel` 的符号链接，保存或复制工程时请保留它和隐藏目录 `.tuyaopen`、`.vscode`。

## 立即体验手机和音箱控制

下载仓库后，用浏览器打开 [离线交互预览](./panel/preview.html)。只有这个 HTML 文件也能在浏览器中运行，不需要登录、网络、蓝牙或开发板。修改源码后，在 VS Code 选择「终端 → 运行任务 → AirBridge · 生成离线交互预览」，再重新打开文件。生成过程需要本地已有的 Node.js 和面板依赖。

1. 点机身切换角度，或点右上角的书本查看[交互指南](GUIDE.md)。点 RESET、红键和屏幕查看用途。
2. 点蓝牙图标，断开示例手机，再开启配对。回到首页试播放、暂停和切歌。
3. 暂停后点左右音箱。首次搜索完成后可给左右各选一台，回首页保存。点双箭头可互换左右。
4. 点击「声道测试」。预览只演示测试状态，不发声。演示按钮在旁边或下方。

此预览用面板的 React 页面和本地模拟设备运行，适合检查按钮和状态变化。真实设备的声音、双音箱同步和云端授权需要实机验证。

## 在插件中预览小程序

1. 以下步骤使用 TuyaOpen IDE 1.3.2。先在「终端 → 运行任务」选择「AirBridge · 构建 Ray 面板」，已有最新的 `panel/dist/tuya/app.json`、`app.js` 和页面文件可跳过。若缺少依赖，参见 [面板说明](./panel/README.md)。
2. 运行「AirBridge · 检查 TuyaOpen 面板」。它调用扩展自带的 CLI 检查工程和清单，验证 14 个功能点、首页路径和已缓存的预览运行时，并在本地执行组件及交互测试。该任务不会安装运行时或启动服务。
3. 按 `⇧⌘P` 打开命令面板，搜索 `TuyaOpen: Open MiniApp Panel`，选择模拟设备模式（Mock）。执行 `TuyaOpen: Start MiniApp Dev Server` 启动，使用 `TuyaOpen: Reload MiniApp Preview` 刷新，结束时执行 `TuyaOpen: Stop MiniApp Dev Server`。
4. 如果 IDE 提示安装运行时或下载依赖且需要保持离线，请取消并使用上面的 HTML。工作区已关闭 SDK 自动克隆和自动初始化。插件其他服务仍受其自身设置控制。

**官方模拟设备的能力有限。** 它能读取 `src/devices/schema.ts` 中的 DP 101–114，但没有 ESP32 的控制逻辑。页面首次加载会向 DP 101 发送刷新指令。如果没有匹配的 DP 102 回执和 DP 103 状态，页面会提示等待或刷新，手机列表与音箱操作也可能不出现。完整模拟请打开离线交互预览。

## 在终端启动扩展自带的 CLI

在 `tuya/` 下执行以下命令。使用 Node.js 22 或以上版本，系统 PATH 需能找到 Node.js 和 npm。无需全局安装 `tuyaopen-cli`。

```sh
node tools/ide-preview.cjs --check
node tools/ide-preview.cjs --serve
```

也可运行「AirBridge · 启动 TuyaOpen CLI 预览」。脚本检查本地缓存和 Ray 产物后，使用开发端口 5317 调用扩展的 `miniapp preview --emit-url`。复制终端中 `preview_url` 返回的**完整网址**到本机浏览器，保留页面路由与模拟设备参数。不要直接打开开发端口。只在受信任的网络中运行本地开发服务，用 `Ctrl+C` 停止。端口冲突时可使用以下原生命令更换端口。

```sh
node "$HOME/.vscode/extensions/tuya.tuyaopen-1.3.2/out/cli/cli.js" miniapp preview --project-root . --port 5417 --emit-url
```

脚本默认从 `~/.vscode/extensions/tuya.tuyaopen-1.3.2` 找扩展。其他安装路径可通过环境变量 `TUYAOPEN_IDE_PATH` 指定，目录内应有 `out/cli/cli.js`。脚本使用该版本的内部检查接口。原生 CLI 在缓存或构建产物缺失时可能尝试安装依赖。

## 面板 0.2.0

仓库中的小程序版本为 0.2.0。新增遥控沿用现有 DP 101 和 103，无须新建产品或分配新的 DP 编号。

仓库与导出包中的产品 PID 和面板 App ID 均留空。请在独立 [Tuya MiniApp IDE](https://developer.tuya.com/cn/miniapp/guide/start) 选择你的面板小程序和产品，工程根目录选择 `tuya/panel/`，构建目录为 `dist/tuya`。不要使用自动生成模板覆盖页面和功能点。

面板 `0.2.0` 已全量发布，平台「正式版本」列表已核对。中文名称为「AirBridge 双声道音频桥」，英文名称为「AirBridge Audio」。进入[小程序控制台](https://platform.tuya.com/miniapp/)的 AirBridge Audio，打开「版本管理」核对审核和正式版本。使用自己的产品时，还需在硬件产品的「设备交互」中选择面板。样机已通过 USB 写入固件及专属授权，步骤见[动态写入授权](README.md#通过-usb-动态写入授权)。

独立 IDE 以 IDE 模式打开 `panel/` 时会自动运行 npm install。项目中的 `.npmrc` 让安装沿用锁文件的依赖解析方式并优先使用缓存。`publicRoot` 指向项目内的 `cdn/`，本版不需要外部图片。命令行打包前先结束 IDE 的监听构建，再运行 `npm run check`，以免把开发调试文件装进导出包。

## 工程边界

- `firmware/` 是独立的 ESP-IDF 工程。请沿用它自己的构建流程。此工作区只启用 TuyaOpen 的 MiniApp 面板，未配置 `tos.py`、模板创建或一键烧录。
- 本地预览使用开发模式。正式打包需要真实产品信息，勿用虚构的 PID 或 App ID 填充字段。要在独立的 Tuya MiniApp IDE 中关联产品，请导入含 `project.tuya.json` 的 `panel/` 目录。
