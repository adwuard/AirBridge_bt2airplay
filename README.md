# AirBridge AB-04 · ESP32 蓝牙转 AirPlay 音频桥

手机通过蓝牙 A2DP 把音频发给 ESP32，ESP32 再通过 Wi-Fi 转发到 AirPlay 音箱。本仓库收录 **AB-04 外壳、HMI-04D 显示按键板和焊接工装**，不含固件。

![AB-04 象牙白机甲外壳、四色面板与铜质六角 SMA 短棒天线](hardware/front-1.png)

**象牙白非对称版** · [背面](hardware/rear-1.png) · [OLED 屏窗](hardware/window-1.png) · [白壳 AMS 工程](hardware/bambu/AB04-P2S-AMS-White.3mf) · [单色与试装工程](hardware/bambu/AB04-P2S.3mf) · [整机 BOM](hardware/BOM.xlsx) · [带图清单](hardware/BOM.html)

**首件打样版** · 机身 94 × 40 × 20.4 mm，含键帽高约 23 mm。示例短棒天线外露 48 mm，装好后全长约 142 mm。图中屏幕为测试画面。实物装配、射频性能和 HomePod 播放仍待验证。

[装配手册](hardware/README.md) · [分盘打印](hardware/bambu/README.md) · [上板接线](hardware/pcb/LCEDA/README.md) · [剖面与间隙](hardware/Sections.md)

## 先看结构

| 外壳与板组拆解 | HMI-04D 正面与背面 |
|:---:|:---:|
| ![装饰面板、键帽、上壳、OLED、上板、主板和底盖](hardware/open-1.png) | ![上板元件面与焊接面，标出屏幕引脚、按键、地线和仓库二维码](hardware/pcb/LCEDA/proof.png) |
| 两排 19 针直焊，板间净距 6.00 mm | 两层板，65.5 × 30 × 1.6 mm |

在 GitHub 选择 **Code → Download ZIP** 并解压，或克隆仓库。用浏览器打开本地 [hardware/AB04-3D.html](hardware/AB04-3D.html)，默认显示象牙白版，可离线旋转、分层拆解、查看四视图和剖面。选择「查看尾线」能看到 IPEX 线端随同轴线脱离板座。选择「试插线头」可检查 USB-C 包胶与壳体的间隙。

## 象牙白非对称上壳

![背面七道斜栅、三个横孔和错位面板线](hardware/rear-1.png)

背面分成七道斜栅和三个横孔。正面把八道斜栅移到 USB-C 一侧，右侧保留大块白面，刻入「04」。浅台阶、圆形检修盖和折线与上壳一起打印。可选[红灰水贴](hardware/AB04-markings.svg)，按 A4 原大打印。

| 正面 · 素白 | 正面 · 水贴示意 |
|:---:|:---:|
| ![正面八道斜栅和 04 凹字](hardware/grille-1.png) | ![正面四色面板及红灰色水贴](hardware/marked-1.png) |

## OLED 屏窗

| 正视 · 最外圈像素 | 斜视 45° · 最外圈像素 |
|:---:|:---:|
| ![正视四角与外圈像素](hardware/window-aa-1.png) | ![斜视下边缘和四角](hardware/window-45-1.png) |

内口 **23.20 × 12.40 mm**，四角 R0.80，内沿以 R0.32 圆弧过渡至 45° 斜面。按居中的 21.76 × 10.88 mm 有效显示区（AA）建模，板组移到限位时，正视最小边距约 0.46 mm。按模型从法线向各方向偏转 45° 以内开口均无遮挡。更低的视角可能遮住边缘。图中的亮线仅用于检查显示边界。离线 3D 页可点「正面」「背面」或「OLED 屏窗」放大查看。

先用单色第 2 盘的 [00 试片](hardware/case/00-fit-check.stl)对准实际亮屏。玻璃上方名义间隙 0.26 mm，板组上抬后只剩 0.11 mm。扣盖前请[实测叠高](hardware/Sections.md)，避免压到玻璃。

**已有上一版机甲白壳**，可保留 01 上壳。只缺屏托时打开 [29 号单件补打工程](hardware/bambu/AB04-OLED-29.3mf)，约 9 分钟、0.17 g。要装标准扎带，另打带横向线桥的 [02 底盖](hardware/case/02-base.stl)。单色第 3 盘也使用机甲上壳。石墨黑 AMS 保留[原版单侧盲槽](hardware/case/classic/01-shell.stl)。

## 3D 打印壳件

[整机 BOM](hardware/BOM.xlsx) 首页列出 8 个打印件和 13 项采购与耗材。下表各件每台用 1 个。按白壳版备料，工程 1 至 4 号依次为石墨黑、蓝、象牙白、红，5 号为 Bambu PETG Translucent 无色透光料。

| 打印盘 | 分件文件 | 用料 |
|---|---|---|
| 白壳 AMS 第 1 盘 | [01 机甲上壳](hardware/case/01-shell.stl)、[02 底盖](hardware/case/02-base.stl) | 3 号象牙白 PETG |
| 白壳、黑壳 AMS 第 1 盘或单色第 3 盘 | [29 OLED 加高托架](hardware/case/29-OLED-saddle.stl) | 随壳色，白壳用 3 号象牙白 PETG |
| 白壳 AMS 第 2 盘 | [03 一体装饰板](hardware/case/03-faceplate-4C.3mf)、[04 SMA 压片](hardware/case/04-SMA-key.stl)、[12 配置键帽](hardware/case/12-button-gap-0.2.stl)、[23 复位键帽](hardware/case/23-reset-gap-0.2.stl) | 四色面板、红色压片和配置键帽、象牙白复位键帽 |
| 白壳、黑壳 AMS 第 3 盘或单色第 6 盘 | [28 加长导光柱](hardware/case/28-light-guide.stl) | AMS 工程 5 号透明 PETG，独立打印 |

17 号桌托按需选用。试片、备用键帽和焊接工装见「打印与试装」页。另保留[石墨黑效果图](hardware/front-0.png)和[黑壳 AMS 工程](hardware/bambu/AB04-P2S-AMS.3mf)。

## 备料与打样

| 用途 | 文件 | 使用要点 |
|---|---|---|
| 采购与核对 | [图解 BOM](hardware/BOM.html) · [Excel](hardware/BOM.xlsx) · [1∶1 对孔图](hardware/pcb/AB-04-1to1.svg) | 微雪 ESP32-DEV-KIT-WROVER-IE、0.96 英寸 SSD1306、两颗 B3F-1000。纸样按 100% 打印 |
| 编辑上板 | [嘉立创 EDA 专业版](hardware/pcb/LCEDA/AirBridge-AB04.epro2) · [目录工程](hardware/pcb/LCEDA/AirBridge-AB04/) · [KiCad 参考板](hardware/pcb/HMI-04.kicad_pcb) | 单文件与目录版二选一，修改后重新覆铜并做 DRC |
| 上板试制 | [嘉立创 Gerber 含钻孔](hardware/pcb/LCEDA/HMI-04-JLC-Gerber.zip) · [网表与检查记录](hardware/pcb/LCEDA/checks.json) | 试制用此压缩包。先核对实板孔位、OLED 极性及板框缺口 |
| 打印外壳 | [白壳 AMS](hardware/bambu/AB04-P2S-AMS-White.3mf) · [单色与试装 6 盘](hardware/bambu/AB04-P2S.3mf) · [分件 STL](hardware/case/) | Bambu Studio 选择「打开为工程」。预设为 P2S、0.4 mm 喷嘴、PETG |
| 定位与焊接 | [工装 1 盘](hardware/bambu/AB04-Solder.3mf) · [焊接图解](hardware/AB04-Solder.html) | 30 号定距条两件，31 号底托一件。图解需与同目录的三张工装图一起下载 |

## OLED 加高托架和尾线固定

![29 号加高托架单件与装在 OLED 背面的效果](hardware/support-1.png)

**29 号在整机 BOM 第 9 行。** 白壳 AMS 第 1 盘中，底盖下方的横梁可单独选中打印。两端支脚高 2.40 mm，凸台对准屏板下侧两孔，孔距 23.44 mm。J2 保留 2.54 mm 高胶座，支脚与屏板背面留 0.14 mm。装好后复核玻璃高度。

| 02 底盖 · 尼龙自锁扎带 | HMI 背面 · 方形 EVA 轻压 IPEX |
|:---:|:---:|
| ![扎带横穿线桥，松束两段同轴线](hardware/tie-1.png) | ![上板抬起和装入后泡棉与扣头的位置](hardware/eva-1.png) |

[离线装配预览](hardware/AB04-3D.html)中可切换「29 加高托架」「扎带与线桥」「IPEX 泡棉」。泡棉含胶厚 2.50 mm 仅为本模型试配值，实装先测扣头与上板间的净隙。

## 首件装配顺序

1. **先试两端。** 单色第 1 盘试 SMA 法兰、压片和补口。第 2 盘用实物试屏窗、USB-C、卡扣和两颗键帽。上壳的 C 槽朝下，底盖向上补齐下半孔，两个壳件要配套使用。
2. **打印主体和导光件。** 白壳和黑壳 AMS 各有 3 盘。四槽 AMS 打完前两盘再换入透明料，打印第 3 盘时把工程 5 号映射到实际槽位。无 AMS 时打单色第 3、6 盘。试放 29 号托架，核对孔距与屏板背面空间。
3. **先接尾线再叠板。** 断电扣好 IPEX，用定距条控制板间距，量净隙后在上板背面贴[方形泡棉](hardware/EVA-fit.svg)。先点焊两排各第 4、17 针，翻面固定另一端，抽出定距条后复测四角。最后焊 OLED。元件面朝上、USB-C 朝左时，J2 从左到右为 GND、3V3、SCL、SDA。
4. **合盖后装天线。** 将法兰放进底盖，装好双柱压片，用 T18R 扎带松束两段同轴线后扣合上壳。手拧标准 SMA 公头的直式短棒天线，检查六角螺母能否自由旋转，再试按键回弹和 USB-C 插拔。

| USB-C 分层开孔 | SMA 铜质六角接头 |
|:---:|:---:|
| ![USB-C 母座开孔和线头包胶让位](hardware/usb-1.png) | ![铜质六角螺母与外壳沉台](hardware/smahex-1.png) |
| 内孔 9.55 × 3.90 mm，外口 15.60 × 8.20 mm | 示例螺母对边 8 mm，沉台直径 12.4 mm |

## 第二条斜栅的全长光窗

| 出光效果示意 | 插入与固定 |
|:---:|:---:|
| ![第二条斜栅亮灯示意，其他四条保留盲槽](hardware/light-1.png) | ![导光件从上壳外插入，由装饰板固定宽肩](hardware/guide-1.png) |

[28 号导光件](hardware/case/28-light-guide.stl)高 13.40 mm，出光端长 10.00 mm，覆盖 9.20 mm 长的完整内口。**请配套打印新版 01、03、28**。AMS 第 3 盘仅含一根导光柱，预设 Bambu PETG Translucent，约 13 分钟、0.32 g。单色第 6 盘提供同一件，任选其一。灯光为示意，均匀度与串光需实测。

## 设计与验证

参数化外壳见 [model.py](hardware/case/model.py)，PCB 布局见 [board.py](hardware/pcb/board.py)，3D 预览源文件见 [preview/](hardware/preview/)。[重建与检查说明](hardware/BUILD.md)列出了依赖和命令。

已核对原理图、PCB 与 50 个器件孔，回读了 Gerber 和钻孔文件，并对 12 个外壳及试装打印盘、1 个托架补打盘和 1 个工装盘做过离线试切。按 [9 组板位偏移数据](hardware/AB04-gaps.csv)，键帽与开关的最小轴向余隙约 0.05 mm，USB-C 圆角最小余量约 0.066 mm。打印收缩、板翘和焊接误差都可能影响配合，请先试装。
