# AirBridge AB-04 · 蓝牙转 AirPlay 音频桥

[English](README.md) · **简体中文**　/　[使用指南](tuya/GUIDE.md) · [本地直连](standalone/) · [涂鸦接入](tuya/) · [制作资料](production/) · [开发入口](docs/development.md)

**让没有 AirPlay 的手机、平板或电脑也能用一对 HomePod 听歌。** 在蓝牙列表选择 AirBridge，ESP32 就会通过家里的 Wi-Fi 把声音发给选好的音箱。设置完成后，接上 USB 电源即可独立工作。

![AB-04 机身设计渲染图](docs/images/hardware/front-1.png)

## 先用裸板听一次

样机采用微雪 **ESP32-DEV-KIT-WROVER-IE N16R8**。通电前先接好 2.4 GHz 外置天线。主控需要经典蓝牙和 PSRAM，ESP32-S3 不适用。首测只需板上的 BOOT 键，屏幕和外接按键可以后装。

| 选择固件 | [本地直连版](standalone/) | [涂鸦版 0.4.0](tuya/) |
|---|---|---|
| 配网 | 连接临时热点，输入四位网页管理码 | 涂鸦智能 App 通过 BLE 添加设备 |
| 控制 | 局域网网页，无需云账号 | AirBridge Audio 小程序 0.4.3 |
| 开发环境 | ESP-IDF 6.0.1 | ESP-IDF 5.4、TuyaOpen Core、关联面板和单板授权 |
| 输出 | 单只立体声或两只分播左右声道 | 复用同一音频引擎，另有手机管理和会话历史 |

1. [选择一个版本并烧录](docs/setup.md)。板子和音箱接入同一可信局域网，音箱需支持无需密码的经典 AirPlay UDP 接收。
2. **先调低两只音箱的音量。** 蓝牙音频按收到的电平转发。给左右声道各选一台不同的音箱，保存后做 6 秒声道测试。方向反了可以互换。
3. 开启配对，在两分钟内连接 **AirBridge** 并选为媒体输出。若声道测试有声而音乐无声，先检查手机输出和蓝牙连接。

## AirBridge Audio 小程序

面板打开或回到前台时跟随涂鸦 App 语言，中文环境显示简体中文，其他语言使用英文。无法读取 App 语言时参考手机系统语言。手机和音箱名称保留原文。离线预览跟随浏览器，也可以手动切换英文和简体中文。

![离线面板中的双音箱连接、声道选择和使用指南](docs/images/panel.png)

| 入口 | 操作 |
|---|---|
| 蓝牙 | 最多记住 8 部手机，同时播放 1 路。可置顶、切换、断开、忘记和开关自动回连 |
| 左右音箱 | 点 L 或 R 搜索、选择并保存，支持左右互换和语音测试 |
| 播放 | 支持 AVRCP 的手机可播放、暂停、切歌。停止转发后手机可能继续播放 |
| 使用指南 | 点机身图找按键、接口和灯条，按图完成配网，查看 OLED 示例 |

**没有板子也能试。** 安装 Node.js 22 和 npm，在仓库根目录运行 `make preview`，打开 `tuya/panel/preview.html`。演示使用模拟设备，不会发声。[面板开发](tuya/panel/) · [图文说明书](tuya/GUIDE.md) · [DP 101–114](tuya/PROTOCOL.md)

## 怎么看音频质量

![模拟趋势中第八个采样的输出码率为 1590 kbps，输入缓冲仅余 125 ms](docs/images/quality.svg)

在离线演示点「模拟趋势」。图中第八个采样点的码率达到 **1590 kbps**，高于平均值，但输入缓冲只剩 **125 ms**。这时蓝牙输入稍有中断就可能听到卡顿。

- **概览**按包统计计划发送到本地套接字接受之间的迟延。8 ms 起标橙，16 ms 起标红。这个数值无法代表音箱实际出声延迟。
- **趋势**提供码率、缓冲、Wi-Fi 信号和丢包。码率虚线表示采样均值，丢包柱仅在较上次采样新增发送失败时标红。
- **历史**可以从设备同步本次开机以来最近 12 次已完成的转发摘要。设备本地逐包统计，播放中每 5 分钟上报，结束补报，也能手动刷新。

## 机身操作

| 播放 | QoS | 发包迟延 |
|:---:|:---:|:---:|
| ![播放](tuya/panel/src/art/oled_streaming.png) | ![码率与缓冲](tuya/panel/src/art/oled_qos.png) | ![迟发分布](tuya/panel/src/art/oled_delay.png) |

装屏后，用 **BOOT 或红键**短按翻页，按约 1 秒松开确认，按满 2.4 秒松开返回。青色快闪表示正在串流，红色双闪表示最近有原包发送失败，琥珀色双闪提示输入缓冲欠载。白色 RESET 用于重启。[按键和灯效说明](tuya/GUIDE.md) · [离线模拟器](docs/development.md#offline-previews)

## 制作 AB-04

| 机身结构 | HMI-04D 转接板 |
|:---:|:---:|
| ![机身爆炸图](docs/images/hardware/open-1.png) | ![转接板正反面](hardware/pcb/LCEDA/proof.png) |
| [装配图解](hardware/) · [打印工程](production/print/) | [下单资料](production/pcb/) · [可编辑工程](hardware/pcb/LCEDA/) |

从 [BOM](production/BOM.xlsx) 和[试装件](hardware/parts/fit/00-fit-check.stl) 开始，先核对屏窗、USB 插头和天线法兰。运行 `make production` 生成带校验清单的[打样资料包](production/)。图中为设计渲染，整机装配公差和封壳后的无线表现仍待实测。

## 兼容性与隐私

两只 HomePod 已实听验证左右分离，双路共用时钟并在起播前同步预热。两只音箱会各自缓冲，目前没有测量声学偏差，也不支持原生 AirPlay 2 组合播放。[音频实测与局限](docs/audio.md)

音频留在局域网，经典 RAOP 音频流未加密。涂鸦版会上报设备状态、统计以及手机和音箱的显示名称。请勿提交设备授权或私有配置。

独立原型项目，未获得 Apple 背书或 MFi 认证。[第三方声明](standalone/NOTICE) · [字体许可](standalone/OFL-1.1.txt) · [演示依赖许可](tuya/panel/notices/)
