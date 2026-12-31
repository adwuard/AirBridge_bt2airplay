# AirBridge AB-04 · ESP32 蓝牙转 AirPlay 音频桥

[English](README.md) · **简体中文**

**让手机通过蓝牙，把声音送到一只或两只 HomePod。** 手机把 AirBridge 当作蓝牙音箱。板上的 ESP32 接收 A2DP 音频，再通过家庭 Wi-Fi 发给支持经典 AirPlay 的音箱。播放时无需电脑，音频留在局域网内。

[先试面板](#airbridge-audio-面板) · [使用指南](tuya/GUIDE.md) · [固件与配网](#选择固件) · [打样资料](production/) · [硬件与装配](#制作-ab-04) · [实测记录](docs/audio.md)

![AB-04 外观渲染，左侧为 USB-C，正面有 OLED 和配对按键，右侧接外置天线](docs/images/hardware/front-1.png)

## 选择固件

两套固件共用同一套音频代码，配网和控制方式不同。只想验证手机到音箱的播放，先用直连版。已有涂鸦产品和设备授权时，可以直接用涂鸦版。

| | [直连版](standalone/README.md) | [涂鸦版](tuya/README.md) |
|---|---|---|
| 配网 | 临时热点和本地网页 | 涂鸦智能 App 通过 BLE 配网 |
| 管理 | 浏览器，四位管理码 | AirBridge Audio 小程序，设备绑定到家庭 |
| 音箱 | 搜索、单箱、双箱、左右互换 | 点选左右音箱、互换、保存、声道测试 |
| 蓝牙 | 配对、音频输入 | 另支持手机管理、优先回连和播放遥控 |
| 构建环境 | ESP-IDF 6.0.1 | ESP-IDF 5.4、TuyaOpen Core，面板用 Node.js 22 |
| 首次使用 | [编译、烧录和试听](standalone/README.md#首次运行) | [构建](tuya/README.md#本地构建) → [写入单板授权](tuya/README.md#通过-usb-动态写入授权) → [配网](tuya/GUIDE.md#第一次联网) |

**裸板就能试。** 样机使用微雪 ESP32-DEV-KIT-WROVER-IE（N16R8）。需要经典蓝牙和 PSRAM，ESP32-S3 无法替代这块板。外接天线版先接好 2.4 GHz 天线再通电。OLED、按键板和外壳可以后装。

## 从选音箱到听见第一声

1. **接入网络。** ESP32 连 2.4 GHz Wi-Fi，和音箱放在同一个允许设备互访的局域网里。涂鸦版首次添加时找 **AB04**。添加成功后，从 App 首页打开 **AirBridge**。
2. **先测输出。** 选一只音箱并保存，暂停手机播放，调低音箱音量，双击板载 **BOOT / IO0**。直连版会播放 6 秒测试音，涂鸦版会播放左右声道语音。听到声音就能确认板子到音箱的通路。
3. **再连手机。** 没有手机连接时，短按一次 **BOOT / IO0**，在 120 秒内到手机的系统蓝牙设置里选择 **AirBridge**。打开播放器，确认媒体输出已切到 AirBridge。
4. **试第二只音箱。** 暂停播放，选择双音箱模式，分别指定 L、R 两个不同的目标并保存。在网页或小程序点「左右声道测试」或「声道测试」。面对音箱听到的顺序应为左、右、左、右。方向颠倒时直接点「互换左右」。

> **换网才需要长按。** 涂鸦版在音频模式下长按 IO0 满 5 秒再松开，会请求解绑并清除网络设置。普通重启用 EN / RESET。配网和蓝牙音频配对是两个步骤，详见[按键与图文指南](tuya/GUIDE.md)。

## AirBridge Audio 面板

![小程序离线预览，从左至右为双音箱首页、右声道选择和机身交互指南](docs/images/panel.png)

**没有板子也能试。** 下载仓库后，用浏览器打开 [tuya/panel/preview.html](tuya/panel/preview.html)。点 L 或 R 选择音箱，点手机名称管理回连顺序，点书本查看机身部件。预览使用模拟数据，不连接真实设备，也不会发声。

在真机上，小程序用 [14 个 DP](tuya/dps.json) 控制板子。以暂停为例，面板通过 DP 101 下发请求，固件通过 DP 102 回执，播放图标根据 DP 103 的实际音频状态更新。手机播放器需支持 AVRCP。点「停止转发」只会停止往音箱送声音，手机可能仍在播放。

[面板源码](tuya/panel/src/pages/home/) · [TuyaOpen IDE](tuya/IDE.md) · [DP 协议](tuya/README.md#功能点约定) · [固件指令处理](tuya/firmware/main/dp.c)

## 实测到哪一步

| 项目 | 结果与边界 |
|---|---|
| 直连版单音箱 | 44.1 kHz 立体声测试中，调整后的一轮约 93 秒，板端发出 11,692 包，重试后未发出 0 包。无线条件也有变化，详见[两轮对照](docs/audio.md)。 |
| 两只 HomePod | 直连版已实听确认左右分离。两条经典 AirPlay（RAOP）连接共用发送时钟，音箱各自缓冲。暂不支持 AirPlay 2 原生组合时钟同步，实际出声时间差尚未测量。 |
| 涂鸦版 0.2.0 | 实机已完成 BLE 配网、激活、重启恢复和 MQTT 上线。云端收到 DP 103–114，保留了原有手机和音箱记录。面板已发布并在手机上打开。 |
| 待验证 | 手机下发 DP 101 和设备返回 DP 102 的实机联调、涂鸦版长时间双音箱播放、不同手机播放器的遥控表现，以及整机合盖后的射频和机械配合。 |

音频预缓冲目标为 1.2 秒，端到端延迟还包括建连和接收端缓冲。建议先用音乐测试。经典 RAOP 音频流未加密，请在可信网络使用。涂鸦版会同步设备状态和手机、音箱的显示名称。

## 制作 AB-04

**[打样资料](production/)集中存放 BOM、板厂 Gerber、三套打印工程和离线装配图。** 运行 `python3 tools/production.py` 生成带校验清单的 `outputs/AB04-production.zip`。只给板厂发里面的 [Gerber 包](production/pcb/HMI-04-JLC-Gerber.zip)。

| 机身分层 | HMI-04D 显示与按键板 |
|:---:|:---:|
| ![上壳、OLED、上板、开发板与底盖的分层效果](docs/images/hardware/open-1.png) | ![HMI-04D 正反面、屏幕及按键孔位](hardware/pcb/LCEDA/proof.png) |
| [外壳与首件试装](hardware/README.md) · [离线 3D 拆解](production/assembly/AB04-3D.html) | [PCB 与接线](hardware/pcb/LCEDA/README.md) · [焊接工装](production/assembly/AB04-Solder.html) |

建议先用裸板跑通音频，再按 [BOM](production/BOM.xlsx) 备料，打印 [00 试片](hardware/parts/fit/00-fit-check.stl) 核对屏窗和 USB-C 开孔。焊接两排 19 针时，保持上下两块 PCB 的**板间净距为 6 mm**。图中机身为设计渲染，实物尺寸以试装为准。HTML 文件请下载到本地打开。

[单件模型](hardware/parts/) · [分盘打印](hardware/bambu/README.md) · [剖面与间隙](hardware/Sections.md) · [从源码重建硬件](hardware/BUILD.md)

## 开发与测试

[英文安装说明](docs/setup.md)包含两套固件的分步操作。在仓库根目录运行以下测试。直连版用 Python 3 和本机回环网络模拟音箱，无需开发板。涂鸦联调测试还需要 Git、C 编译器、Node.js 22 和 npm。

```sh
python3 -m unittest -v standalone.tests.test_direct
sh tuya/tools/bootstrap.sh
(cd tuya/panel && npm ci --ignore-scripts && npm run check)
sh tuya/tools/test.sh
```

从 [蓝牙输入](standalone/main/source.c) → [缓冲队列](standalone/main/buffer.c) → [RAOP 发送](standalone/main/raop.c) 可以追踪音频路径。[TuyaOpen 接入](tuya/firmware/main/cloud.c) 负责配网和云端消息，授权通过 [USB 工具](tuya/tools/provision.py) 单独写入。仓库不含设备授权、Wi-Fi 密码或已绑定的面板项目 ID。

本项目为独立原型，未声明通过 Apple 或 MFi 认证。参考实现与字体许可见 [NOTICE](standalone/NOTICE) 和 [OFL](standalone/OFL-1.1.txt)，离线预览的第三方许可见 [notices](tuya/panel/notices/)。
