# AirBridge AB-04 / HMI-04D

[English wiring and assembly guide](../../../docs/hardware.md) · [中文首页](../../../README.zh-CN.md)

微雪 ESP32-DEV-KIT-WROVER-IE 上方的 OLED 与按键转接板。开发板、屏幕和天线尾线均为外购件。装配方向是元件面朝上，USB-C 朝左，SMA 朝右。

![蓝色阻焊、白色丝印与沉金焊盘效果预览](proof.png)

[高清正面](front.png) · [高清背面](back.png) · [双层铜图](copper.png) · [原理图](sch.png) · [编辑器截图](pcb.png)

## 打开与修改

- 嘉立创 EDA 专业版可直接导入 [AirBridge-AB04.epro2](AirBridge-AB04.epro2)，无需先解包。
- 目录版打开 [AirBridge-AB04.eprj3](AirBridge-AB04/AirBridge-AB04.eprj3)，请保留同目录的 pcb 和 sch 文件夹。两份是同一设计的独立副本，选其中一份编辑即可。
- 默认隐藏背面丝印以免镜像文字与正面重叠。编辑背面时打开 Bot Silk Layer，隐藏 Top Silk Layer，再切换到背面视角。覆铜是两块可重建的 GND 实心铺铜区。改走线后重新覆铜、执行 DRC、重新导出。
- 字标与等宽字为矢量线条，二维码为填充图形，不依赖电脑字体。图形可在编辑器里选取修改，不能当作单个文字框输入。[legend.py](../legend.py) 包含字形和二维码源数据。
- `esp_bt2airplay` 主字标位于屏幕下方，背面二维码位于两板之间。装配前扫码或拍照留档。按键旁的 TAP PAIR、5S WI-FI 是旧版丝印。0.3.x 固件有屏时单击翻页，无屏时单击配对。换网需二次确认，操作前请核对[直连版说明](../../../standalone/README.md)或[涂鸦版指南](../../../tuya/GUIDE.md)。

## 尺寸与接线

双层 FR-4，65.50 × 30.00 × 1.60 mm。USB 侧外端 R1.50、窄臂靠开口一侧 R1.40、U 槽根部 R1.20、按键端 R2.40。板框由 8 段直线和 8 段相切圆弧组成。全板有 50 个器件通孔，另有 38 个接地过孔。

P1 在上，P2 在下。每排从左到右数 19 孔，间距 2.54 mm，排距 25.40 mm。箭头标第一脚，三横标地，双刻线对应其余五个接线孔。共 8 个排针位置接入 6 个网络，另外 30 孔在上板互相独立。所有位置都可以直焊。已经焊上主板的空脚仍带主板信号。

| 网络 | 主板排针 | 上板连接 |
|---|---|---|
| GND | P1.6、P2.13、P2.19 | J2.1、SW1.3、SW2.2、双面地铜和缝合孔 |
| 3V3 | P1.19 | J2.2 |
| SCL | P2.17 / GPIO22 | J2.3 |
| SDA | P2.14 / GPIO21 | J2.4 |
| KEY | P1.10 / GPIO26 | SW1.2 |
| EN | P1.18 | SW2.3，按下接地复位 |

**元件面 J2 从左到右为 GND、3V3、SCL、SDA。** 从背面焊接时按背面对应丝印操作。P1.1 的 5V 只标识开发板电位，在上板独立，不接入 J2。两键均按 B3F-1000 四脚常开布局，使用对角两脚，另两脚不外接。先核对 [微雪引脚图](https://docs.waveshare.net/ESP32-DEV-KIT-XX/)，再在主板断电状态下确认三处 GND 互通。用 [1∶1 纸样](../../../production/pcb/AB-04-1to1.svg)复核首孔距板端 4.04 mm 的假设、屏幕引脚顺序和天线扣座净空。

## 配置与硬件复位

两颗开关均选 [Omron B3F-1000](https://omronfs.omron.com/en_US/ecb/products/pdf/en-b3f.pdf#page=4)，常开直插，6 × 6 × 4.3 mm，脚距 6.5 × 4.5 mm。上板左下角为坐标原点，SW1 中心 (59.00, 15.00)，SW2 中心 (57.50, 24.80) mm。两颗都焊四脚，PCB 各使用对角两脚 2、3，另两脚 1、4 在板上不布线。合板前断电测 KEY 和 EN 到 GND，分别按下对应开关时应导通，松开应断开。

SW1 用红色大帽。白色小帽 SW2 和主板 EN 并联，轻按松开重启，保留配置。搭配同版本的上壳、面板、12 和 23 号键帽。[ESP32 复位信号](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32/schematic-checklist.html)

J2 与屏板直焊。保留 2.54 mm 高的塑胶座，按高度实配。主板至上板净距 6.00 mm。两处都用 2.54 mm 针距，焊接前核对成品孔与实针能否顺畅配合。屏下焊点含余脚控制在 0.70 mm 内，先焊双排针再焊屏板。

## 生产文件与检查

[嘉立创 Gerber 与钻孔文件](../../../production/pcb/HMI-04-JLC-Gerber.zip) · [规则检查和逐针网表](checks.json)

- 50 个器件通孔为 Ø1.00 mm，焊盘 Ø1.80 mm。38 个排针孔、4 个屏幕孔、8 个开关孔，均为直插。另有 38 个 GND 过孔，孔径 Ø0.30 mm，外径 Ø0.65 mm，双面阻焊均未开窗。过孔盖油不能保证孔被填实。[嘉立创过孔工艺说明](https://www.jlc.com/portal/server_guide_15544.html)
- 专业版 4.1.128 的原理图与 PCB 检查通过。按 Gerber 回读，铜到板边最小约 0.42 mm，正反面丝印距阻焊开窗分别至少约 0.18、0.21 mm。两层各自的地铜均连通，38 个过孔都落在同一地网上，未检测到孤立铜块。
- 二维码含四格静区，单格 0.38 mm，总边长 14.06 mm。已从底层丝印的背视图读回完整 URL。试制时避免把生产编号放在二维码或字标上。背面反光、油墨扩散和实际手机扫码仍需首件验证。
- 预览模拟蓝色阻焊、白色丝印和沉金焊盘。颜色与表面处理需在下单时选择。生产以本版 Gerber 为准。尚未打板、试装或做射频实测。

## 复核与生成

按[硬件构建说明](../../BUILD.md)配置 Python 环境后，在仓库根目录执行以下命令。

```sh
python hardware/pcb/check.py
python hardware/pcb/check_jlc.py
python hardware/pcb/board_mesh.py
```

- `check.py` 核对 KiCad、结构模型、生产包的铜层和孔位。
- `check_jlc.py` 比对单文件工程和检查记录，核验二维码，并在 `.work/ab04/` 生成 `front.png`、`back.png`、`proof.png`。确认预览后再更新本目录的图片。
- `board_mesh.py` 从同一个生产包生成可旋转的裸板模型 `.work/ab04/HMI-04D.glb`。这些本地预览文件不随仓库分发。
- 修改孔位后，运行 `python hardware/pcb/template.py` 更新 `production/pcb/AB-04-1to1.svg`。按 A4 原尺寸打印，核对 50 mm 标尺。
