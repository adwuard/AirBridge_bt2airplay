# AirBridge AB-04 · ESP32 蓝牙转 AirPlay 音频桥

手机通过蓝牙 A2DP 把音频发给 ESP32，ESP32 再通过 Wi-Fi 转发到 AirPlay 音箱。本仓库收录 **AB-04 外壳、HMI-04D 显示按键板和焊接工装**，不含固件。

| [象牙白外壳](hardware/bambu/AB04-P2S-AMS-White.3mf) | [石墨黑外壳](hardware/bambu/AB04-P2S-AMS.3mf) |
|:---:|:---:|
| ![象牙白壳配四色面板、铜质六角 SMA 与短棒天线](hardware/front-1.png) | ![石墨黑壳配四色面板、铜质六角 SMA 与短棒天线](hardware/front-0.png) |

**首件打样版** · 机身 94 × 40 × 20.4 mm，含键帽高约 23 mm。示例短棒天线外露 48 mm，装好后全长约 142 mm。图中屏幕为测试画面。实物装配、射频性能和 HomePod 播放仍待验证。

[装配手册](hardware/README.md) · [采购清单](hardware/BOM.xlsx) · [分盘打印](hardware/bambu/README.md) · [上板接线](hardware/pcb/LCEDA/README.md) · [剖面与间隙](hardware/Sections.md)

## 先看结构

| 外壳与板组拆解 | HMI-04D 正面与背面 |
|:---:|:---:|
| ![装饰面板、键帽、上壳、OLED、上板、主板和底盖](hardware/open-0.png) | ![上板元件面与焊接面，标出屏幕引脚、按键、地线和仓库二维码](hardware/pcb/LCEDA/proof.png) |
| 两排 19 针直焊，板间净距 6.00 mm | 两层板，65.5 × 30 × 1.6 mm |

在 GitHub 选择 **Code → Download ZIP** 并解压，或克隆仓库。用浏览器打开本地 [hardware/AB04-3D.html](hardware/AB04-3D.html)，可离线旋转、分层拆解、查看四视图和剖面。选择「查看尾线」能看到 IPEX 线端随同轴线脱离板座。选择「试插线头」可检查 USB-C 包胶与壳体的间隙。

## 准备零件

| 用途 | 文件 | 使用要点 |
|---|---|---|
| 采购与核对 | [图解 BOM](hardware/BOM.html) · [Excel](hardware/BOM.xlsx) · [1∶1 对孔图](hardware/pcb/AB-04-1to1.svg) | 微雪 ESP32-DEV-KIT-WROVER-IE、0.96 英寸 SSD1306、两颗 B3F-1000。纸样按 100% 打印 |
| 编辑上板 | [嘉立创 EDA 专业版](hardware/pcb/LCEDA/AirBridge-AB04.epro2) · [目录工程](hardware/pcb/LCEDA/AirBridge-AB04/) · [KiCad 参考板](hardware/pcb/HMI-04.kicad_pcb) | 单文件与目录版二选一，修改后重新覆铜并做 DRC |
| 上板试制 | [嘉立创 Gerber 含钻孔](hardware/pcb/LCEDA/HMI-04-JLC-Gerber.zip) · [网表与检查记录](hardware/pcb/LCEDA/checks.json) | 试制用此压缩包。先核对实板孔位、OLED 极性及板框缺口 |
| 打印外壳 | [单色与试装 6 盘](hardware/bambu/AB04-P2S.3mf) · [黑壳 AMS](hardware/bambu/AB04-P2S-AMS.3mf) · [白壳 AMS](hardware/bambu/AB04-P2S-AMS-White.3mf) · [分件 STL](hardware/case/) | Bambu Studio 选择「打开为工程」。预设为 P2S、0.4 mm 喷嘴、PETG |
| 定位与焊接 | [工装 1 盘](hardware/bambu/AB04-Solder.3mf) · [焊接图解](hardware/AB04-Solder.html) | 30 号定距条两件，31 号底托一件。图解需与同目录的三张工装图一起下载 |

## 首件装配顺序

1. **先试两端。** 单色第 1 盘试 SMA 法兰、压片和补口。第 2 盘用实物试 USB-C、卡扣和两颗键帽。上壳的 C 槽朝下，底盖向上补齐下半孔，两个壳件要配套使用。
2. **选一套主体。** 单色用第 3 盘，四色从两个 AMS 工程中任选一套，打第 1、2 盘。白壳的上下壳使用 3 号象牙白，保留石墨黑背板。两种方案都要另打单色第 6 盘的透光件。屏托按实际 OLED 背面空间选配。
3. **先接尾线再叠板。** 断电扣好 IPEX，用定距条控制板间距。先点焊两排各第 4、17 针，翻面固定另一端，抽出定距条后复测四角。最后焊 OLED。元件面朝上、USB-C 朝左时，J2 从左到右为 GND、3V3、SCL、SDA。
4. **合盖后装天线。** 将法兰放进底盖，装好双柱压片，整理同轴线后扣合上壳。手拧标准 SMA 公头的直式短棒天线，检查六角螺母能否自由旋转，再试按键回弹和 USB-C 插拔。

| USB-C 分层开孔 | SMA 铜质六角接头 |
|:---:|:---:|
| ![USB-C 母座开孔和线头包胶让位](hardware/usb-0.png) | ![铜质六角螺母与外壳沉台](hardware/smahex-0.png) |
| 内孔 9.55 × 3.90 mm，外口 15.60 × 8.20 mm | 示例螺母对边 8 mm，沉台直径 12.4 mm |

## 第二条斜栅的全长光窗

| 出光效果示意 | 插入与固定 |
|:---:|:---:|
| ![第二条斜栅亮灯示意，其他四条保留盲槽](hardware/light-0.png) | ![导光件从上壳外插入，由装饰板固定宽肩](hardware/guide-0.png) |

[28 号导光件](hardware/case/28-light-guide.stl)高 13.40 mm，出光端长 10.00 mm，覆盖 9.20 mm 长的完整内口。**请配套打印新版 01、03、28**。用单色第 6 盘单独换透明或乳白透光 PETG，约 11 分钟、0.33 g。灯光为示意，均匀度与串光需实测。

## 设计与验证

参数化外壳见 [model.py](hardware/case/model.py)，PCB 布局见 [board.py](hardware/pcb/board.py)，3D 预览源文件见 [preview/](hardware/preview/)。[重建与检查说明](hardware/BUILD.md)列出了依赖和命令。

已核对原理图、PCB 与 50 个器件孔，回读了 Gerber 和钻孔文件，并对 10 个外壳及试装打印盘和 1 个工装盘做过离线试切。按 [9 组板位偏移数据](hardware/AB04-gaps.csv)，键帽与开关的最小轴向余隙约 0.05 mm，USB-C 圆角最小余量约 0.066 mm。打印收缩、板翘和焊接误差都可能影响配合，请先试装。
