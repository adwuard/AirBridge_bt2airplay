# AirBridge · 涂鸦智能小程序面板 0.2.0

[English setup](../../docs/setup.md#tuya) · [设备使用指南](../GUIDE.md)

本项目采用 Ray 1.7.55、React 17、TypeScript 和 DeviceKit，面向单台 AirBridge。设备通过 DP 101 接收指令，通过 102–114 上报结果和状态。音频始终由板子转发，手机面板只负责控制。

## 本地运行

在本目录使用 Node.js 22。已有依赖时可跳过第一条命令。

```sh
npm ci --legacy-peer-deps --ignore-scripts
npm run check
npm run preview
```

- `npm run check` 执行类型检查、Node 测试、Ray 生产构建，并检查正式包包含 DeviceKit 接口且没有离线模拟设备标识。单独构建用 `npm run build`。
- 打开生成的 [preview.html](./preview.html) 可直接操作同一份 TSX 界面。在面板旁边或下方有模拟播放、掉线、单次失败开关。可先断开示例手机，再开启配对，约 3 秒后模拟接入另一部手机。声道测试只演示状态，持续 6 秒。
- 离线模拟在 `tools/mock.cjs` 中实现。预览脚本用浏览器元素代替 Ray 的 View、Text 和 Image，使用本地 React 包，无需联网。正式包没有模拟入口，缺少真实设备 ID 时仍可查看交互指南。浏览器预览不能验证涂鸦宿主渲染、设备授权或音频效果。

## 接入涂鸦

1. 在涂鸦产品中按 [schema.ts](./src/devices/schema.ts) 配置 14 个对象型字符串功能点。DP 101 为只下发 `wr`，102–114 为只上报 `ro`。单个 JSON 字符串不超过 255 个 UTF-8 字节。勿把这些功能点设成 raw。
2. 在 Tuya MiniApp IDE 导入包含 [project.tuya.json](./project.tuya.json) 的本目录，选择对应的**面板小程序**并关联产品。构建目录为 `dist/tuya`。工作区使用 `projectId` 保存产品 PID，`appid` 保存小程序 ID。仓库和开发包将这两个字段留空。仅在本地关联自己的产品和面板，提交代码前清空两个字段。请勿把产品密钥或设备授权信息写入面板。
3. 从绑定设备打开，启动参数应提供 `query.deviceId`。本应用不向群组发送命令。先看面板是否在线，再确认固件返回手机和已保存音箱。固件与产品功能点需使用同一套约定。
4. 点首页蓝牙图标或手机名称进入蓝牙页。可连接、断开、忘记或调整优先手机，第一项优先回连。配对前先断开已连接手机。点 L 或 R 音箱图标，首次自动搜索，选择一台或分别指定左右声道，返回首页保存后，调低音量再做声道测试。两路独立 AirPlay 会话可能存在延迟差。先在手机上暂停音乐，才能调整输出。

## 交互与图文教程

- 点首页 AB04 机身切换视角。左右音箱可独立选取，点双箭头直接互换已保存的音箱。新选择先暂存，保存失败可重试或取消。原始 CAD 离线渲染了三个角度，机身屏幕仅作示意。是否在线、是否转发以设备上报为准。
- 蓝牙遥控使用 DP 101 的 prev、play、pause、next，DP 103.rc 为真且手机已连接时才可用。回执表示蓝牙指令已发送。播放器是否执行要看手机，A2DP 音频状态决定播放图标。停止转发与暂停手机互相独立。
- 右上角书本打开[六节使用指南](../GUIDE.md)。图中标记对应 [AB04 机身的真实投影点](src/pages/home/manual.tsx)。标签和热点都可操作。OLED 示例使用测试网络地址，来自固件同一套点阵字库。更新字库或界面后，在仓库根目录运行 `node tuya/tools/screens.cjs --write`，再执行 `sh tuya/tools/test.sh` 复核 8 组示例。
- 正式小程序通过 Ray 静态导入本地 PNG，离线演示由 `tools/bundle.cjs` 将本地资源内嵌为 data URI。模拟器不会发出网络请求。系统开启减少动态效果时，支持相关媒体查询的宿主会停用动画。

## 状态与排障

[bridge.ts](./src/devices/bridge.ts) 订阅设备在线与 DP 事件，首次上线和重新上线都会发送 refresh。命令带 8 位随机十六进制请求号，只有匹配 DP 102 回执才解除等待。下发成功不会改动已确认状态。DP 103 报告连接和播放状态，104–107 为手机列表，108–113 为音箱列表，114 为已保存名称。页面仅依据本次会话的搜索来选择新输出，已保存的双音箱可直接互换。设备离线会清空状态，超时后应刷新并核对设备实际状态。

## 官方参考

- [涂鸦面板小程序](https://developer.tuya.com/cn/miniapp/solution-panel/ability) 和 [全局配置](https://developer.tuya.com/cn/miniapp/develop/miniapp/framework/app/config)
- [启动参数](https://developer.tuya.com/cn/miniapp/develop/ray/api/base/container/getLaunchOptionsSync)、[设备信息](https://developer.tuya.com/cn/miniapp/develop/ray/api/device-info/info/getDeviceInfo)、[设备在线事件](https://developer.tuya.com/cn/miniapp/develop/ray/api/device-info/info/onDeviceOnlineStatusUpdate)
- [下发 DP](https://developer.tuya.com/cn/miniapp/develop/ray/api/device-control/dp/publishDps)、[订阅 DP](https://developer.tuya.com/cn/miniapp/develop/ray/api/device-control/dp/onDpDataChange)、[确认弹窗](https://developer.tuya.com/cn/miniapp/develop/ray/api/ui/interaction/showModal)
- TuyaOpen IDE 1.3.2 的 miniapp-template 及 `@ray-js/api` 的 DeviceKit 类型和导出。固定版本里的 `device.publishDpsBase` 对应原生 `ty.device.publishDps`，适配层优先检测新版 `device.publishDps`。
