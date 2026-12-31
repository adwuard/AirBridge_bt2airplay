# AirBridge 0.2.0 · TuyaOpen Core

[English setup](../docs/setup.md#tuya) · [中文首页](../README.zh-CN.md)

[打开离线交互面板](panel/preview.html) · [AB04 图文使用指南](GUIDE.md) · [TuyaOpen IDE 使用说明](IDE.md) · [面板源码](panel/src/pages/home/index.tsx) · [14 个 DP 定义](dps.json)

**样机已配网、激活并上线。** 原直连版 v6 已升级到涂鸦版。固件与单板授权分别通过 USB 写入并校验。涂鸦平台已收到 DP 103–114，原配对手机和左右音箱记录保留。已在涂鸦智能 App 打开 AirBridge Audio 面板。手机下发 DP 101、设备返回 DP 102 的完整指令流程还需实机验证。已在 App 中添加的设备不用再配网。新板请参考[动态写入授权](#通过-usb-动态写入授权)和[第一次联网](GUIDE.md#第一次联网)。

## 先试一下

下载仓库后，在浏览器打开本地的 [preview.html](panel/preview.html)。演示使用模拟设备。

1. 点击机身切换斜视和俯视。右上角的书本打开指南，点白色 RESET、红键、灯条、屏幕或接口查看用途。在「涂鸦配网与换网」和「屏幕、按键与灯色」中能切换 OLED 示例。
2. 点 L 或 R 音箱图标，首次进入时会搜索。选中音箱后回到首页，按「保存音箱」才写入配置。两只音箱之间的双箭头可以直接互换已保存的左右声道。播放时需先暂停再调整。
3. 点击「声道测试」，确认后显示约 6 秒的测试状态。离线预览不发声。真实设备上要先调低音量。
4. 点手机名称或蓝牙图标，断开后开启配对。模拟器约 3 秒后接入一部示例手机，可置顶、切换、忘记或关闭自动回连。
5. 试播放、暂停和切歌。沿线移动的光点表示设备正在转发或演示连接变化，无法判断音箱是否真的出声。右上角调节图标可查看 Wi-Fi 信号、丢包、蓝牙遥控及播放状态。
6. 本地预览的演示按钮在面板侧面或下方，能模拟播放、离线和单次失败。重新加载会重置全部示例。

## 设备行为

- **联网**　涂鸦版停用原来的配网热点、网页和 HTTP 接口。涂鸦 App 经 BLE 交付网络与激活信息，ESP-IDF 驱动 Wi-Fi STA，取得地址后持久化，TuyaOpen Core 执行激活、绑定和消息收发。激活上线后设备重启并转入音频模式。掉线由固件重试连接。
- **蓝牙**　最多管理 8 部已配对手机，当前音频源限 1 部。新手机要在手机系统蓝牙设置选择 AirBridge。可连接、断开、忘记或置顶。开启自动回连后，启动或意外断开时按顺序最多尝试两轮。主动断开会暂停主动回连。首次无配对记录时自动开放 120 秒。
- **遥控**　0.2.0 在经典蓝牙阶段启用 AVRCP 控制器。音频和遥控必须连到同一部手机。按键按下与松开发送成功后反馈，播放图标只按设备实际音频状态变化。部分手机或播放器需要先在手机端开始播放。停止转发只停板子发往音箱的音频，暂停才会向手机发送暂停键。
- **输出**　点选后搜索局域网内最多 12 台 AirPlay 音箱。单台播放立体声，双台分别发送左、右声道，保存时拒绝同一台或相同 IP 的两端。独立会话可能有延迟差。换音箱前先暂停手机播放。保存成功后才可试听。
- **按键**　音频模式下，未连接手机时单击 IO0 开启 120 秒配对，双击向已保存的目标播放左右声道提示。长按 5 秒松开请求重置涂鸦绑定和网络，配网期间长按则重启。离线时还应核对账号侧是否移除。此操作保留蓝牙与音箱偏好，不适用于转售清机。
- **隐私**　音频走本地蓝牙与 AirPlay。真实绑定后，手机和音箱的显示名称、选中目标、状态与诊断数据会经涂鸦同步。DP 使用每次开机重新分配的标识，避免将 MAC、IP、Wi-Fi 密码和设备密钥作为 DP 字段。设备名称可能含个人信息。

## 本地构建

使用支持经典蓝牙的原版 ESP32、至少 4 MB Flash 和 PSRAM。保留工程根目录下 `tuya/` 和 `standalone/` 的相对位置。使用 ESP-IDF 5.4、Node.js 22、Git、Python 3 和 C 编译器。第一次下载依赖需要联网。以下命令在工程根目录运行，只做构建与离线测试。

```sh
sh tuya/tools/bootstrap.sh
(cd tuya/panel && npm ci --legacy-peer-deps --ignore-scripts && npm run check && npm run preview)
sh tuya/tools/test.sh
bash tuya/tools/build.sh
# 可选，依赖本机 TuyaOpen IDE 1.3.2 和已缓存的预览运行时
node tuya/tools/ide-preview.cjs --check
python3 tuya/tools/package.py
```

- [TuyaOpen Core](https://github.com/tuya/TuyaOpen-Core/tree/08669e39a318510fe83d7811adfab321a9f94362) 固定至 `08669e39`，按需拉取 IoT 依赖。mDNS 使用 1.16.1。正常环境先激活 ESP-IDF 5.4。若本机没有设置 IDF_PATH，构建脚本也可使用本机 TuyaOpen 的 5.4 安装，并从该安装的 Git 对象还原干净的 mbedTLS 组件至工作目录，不改动共享 SDK。
- 参见[官方 ESP-IDF 接入说明](https://tuyaopen.ai/docs/tuyaopen-core/esp-idf-quick-start)。[官方 ESP-IDF 端口](https://github.com/tuya/TuyaOpen-Core/tree/08669e39a318510fe83d7811adfab321a9f94362/port/esp-idf) 使用 NimBLE。为保留经典蓝牙 A2DP，项目用 [Bluedroid GATT 适配](firmware/port/ab_ble.c) 承接 BLE 配网，两个阶段分开运行。[兼容处理](firmware/compat.cmake) 仅在构建目录生成修订文件。
- IDE 面板在 `tuya/` 打开。若解压工具破坏了符号链接，请检查 `tuya/source/miniapp` 指向 `../panel`。独立小程序 IDE 导入 `tuya/panel/`。Ray 产物在 `panel/dist/tuya/`，构建时核验正式包不含模拟入口。
- 构建结果在 `tuya/firmware/build/`。开发包内的 `tuya/images/` 只提供引导、分区表、应用和偏移说明。解压后可在根目录执行 `shasum -a 256 -c SHA256SUMS` 检查。包内含授权写入工具，不含设备凭据、授权分区镜像、SDK 仓库、node_modules 或本机日志。仓库与开发包中的 PID 和 App ID 均留空。

## 通过 USB 动态写入授权

每台板使用独立的 UUID 和 AuthKey，同一份固件可以用于多台板。以下步骤供新板使用。先用 ESP-IDF 写入本项目的引导、分区表和应用，核对 USB 端口、板载基础 MAC 和产品 PID。关闭串口监视器，保持天线与 USB 连接。不要整片擦除，也不要把已写授权的 Flash 读出来分发。

在工程或开发包根目录执行。以下为 macOS / Linux 示例，单独的 Python 环境不会改变 ESP-IDF 依赖。将端口和 MAC 换成目标板的实际值。

```sh
python3 -m venv .work/provision
.work/provision/bin/python -m pip install esptool==5.7.0 esp-idf-nvs-partition-gen==0.1.9 pyserial==3.5
.work/provision/bin/python tuya/tests/test_provision.py
.work/provision/bin/python tuya/tools/provision.py --port /dev/cu.EXAMPLE --mac 001122334455 --check-setup
```

按提示分别输入 PID（16 位）、UUID（16 或 20 位）、AuthKey（32 位），均为英文字母或数字，区分大小写。终端不回显。工具在内存中生成 NVS 数据，检查目标 MAC、分区表与应用标识，仅写入 `ab_keys`（偏移 `0x310000`，24 KiB），逐字节回读比对后重启。串口出现 `AirBridge: BLE advertising started` 与 `Tuya BLE netcfg ready` 表示固件已开始广播并等待手机配网。工具不向涂鸦提交激活请求。

同一份授权会跳过重复写入。换授权前先确认旧设备已解绑，只有 `ab_cloud` 完全为空时才能用 `--replace` 替换。工具不会清空云端数据区或擦除蓝牙和音箱设置。换网或正常更新应用固件时无需重写授权。开发板未启用 Flash 加密，持有板子的人可能读出凭据。量产前应单独设计凭据保护和烧录流程。

## 已激活但显示离线时

先在涂鸦设备日志中区分「激活」「上线」和「上报」。有激活记录但无上线事件时，先保留绑定并核对 MQTT 连接。样机曾在 Wi-Fi 拿到 IP 后反复出现 TLS 握手错误 `-0x7080`。ESP-IDF 的收发缓冲区分别为 16 KiB、4 KiB，TuyaOpen Core 在未找到统一长度设置时只请求 1 KiB 分片。本项目在 `compat.cmake` 中让涂鸦传输层请求 4 KiB，保留证书验证。改动后首次连接成功，云端收到上线和上报事件。

常规构建默认关闭诊断。若需复查，可在已配置本项目依赖的 ESP-IDF 5.4 环境下进入 `tuya/firmware/`，执行 `idf.py -DAB_SETUP_DIAG=ON build`，只在开发板上更新应用。串口 115200，查看 `ABdiag MQTT up`、`wifi=1 mqtt=1` 和上报返回码。不要直接输出 SDK 完整日志。诊断版和普通版都沿用 0.2.0 版本号，开发包只收录关闭诊断的构建。

## 功能点约定

每个功能点为对象型字符串，内部使用 JSON，最多 255 个 UTF-8 字节。以 [schema.ts](panel/src/devices/schema.ts) 为源，由 `node tuya/tests/integration.cjs --export` 生成[平台配置对照表](dps.json)。平台导入格式需在实际产品中确认。

| DP | 方向 | 内容 |
| --- | --- | --- |
| 101 | 只下发 | 指令，含 8 位十六进制请求号 q 和操作 op |
| 102 | 只上报 | q 与 result，面板只匹配当前请求 |
| 103 | 只上报 | 蓝牙、播放、回连开关、左右标识、配对剩余秒数、信号、丢包、结果码及遥控就绪标志 rc |
| 104–107 | 只上报 | 手机列表，每页 2 项，含标识、名称、连接状态，列表首项优先 |
| 108–113 | 只上报 | 搜索到的音箱，每页 2 项，含标识与名称 |
| 114 | 只上报 | 已保存的左、右音箱名称，单音箱的右侧为空 |

```json
{"q":"abc10001","op":"refresh"}
{"q":"abc10002","op":"auto","on":true}
{"q":"abc10003","op":"scan"}
{"q":"abc10004","op":"route","left":"0123456789AB","right":"FEDCBA987654"}
```

示例标识要换成本次搜索回传的值。单音箱传空字符串作为 right。遥控指令为 `prev`、`play`、`pause`、`next`，均不带 id。若 DP 103 缺少 `rc` 或值为 false，面板禁用遥控，旧版固件仍可管理手机与音箱。另支持 `pair`、`swap`、`channels`、`stop`，以及带手机 id 的 `connect`、`disconnect`、`prefer`、`forget`。回执为 `ok`、`busy`、`invalid`、`failed`、`offline`、`not_found`、`unsupported` 或 `empty`。异步操作的 ok 表示已接受，连接与发声状态以随后上报为准。固件在本次开机内缓存最近 16 个请求号，减少重复下发导致的重复操作。

## 后续云端和实机验证

1. 在涂鸦开发者平台配置自己的产品和面板小程序，按上表核对 DP 101–114。在小程序 IDE 中关联产品 PID 和面板 App ID，提交代码前请清空这两个字段。
2. AirBridge Audio 面板 `0.2.0` 已通过涂鸦审核并全量发布。中文名称为「AirBridge 双声道音频桥」，英文名称为「AirBridge Audio」。中英文简介和展示图均已更新。打开[小程序控制台](https://platform.tuya.com/miniapp/)的「版本管理」查看审核结果和正式版本。发布小程序与在硬件产品上应用该面板是两项独立操作。
3. 在硬件开发页确认目标接入方式与 TuyaOpen Core 及对应授权匹配。固件从独立 `ab_keys` 分区的 `tuya` 命名空间读取 `pid`、`uuid` 和 `authkey`。原网页管理码和本地 UUID 无法用于涂鸦授权。
4. [分区表](firmware/partitions.csv) 保留原 NVS、PHY 与应用起始地址。原 NVS 保存经典蓝牙、优先级和左右音箱，`ab_cloud` 保存涂鸦网络及 Core 数据。旧网页 Wi-Fi 记录不会用于涂鸦配网。样机从直连版 v6 迁移后保留了手机和音箱记录。更早版本的迁移尚未验证。开发版无 OTA 槽位，尚未配置量产 Flash 加密。
5. 下一步验证面板下发与回执、断电恢复、断网回连和解绑。再接两部手机验证优先顺序、手动断开和忘记。在 iOS 和 Android 上分别确认播放、暂停和切歌，核对遥控断开时按钮禁用。最后用低音量提示确认左右方向，持续播放测丢包、内存和同步。已验证的直连版试听结果仅适用于原固件。
