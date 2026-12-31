# AirBridge AB-04 · Bambu Studio 分件打印

[双排针焊接图解与四角测量](../../production/assembly/AB04-Solder.html) · [6 mm 焊接工装](../../production/print/AB04-Solder.3mf)

[交互剖面](../../production/assembly/AB04-3D.html#cut) · [整机剖面图](../../production/assembly/AB04-section.png) · [间隙分析与试装顺序](../Sections.md) · [偏移检查数据](../preview/AB04-gaps.csv)

[打开 3D 多视图](../../production/assembly/AB04-3D.html)　[单色及试装工程](../../production/print/AB04-P2S.3mf)　[象牙白 AMS](../../production/print/AB04-P2S-AMS-White.3mf)　[石墨黑 AMS](options/AB04-P2S-AMS.3mf)　[法兰 1:1 核对图](../../production/assembly/SMA-fit.svg)

**默认使用象牙白机甲上壳。** 每台 8 个打印件。白壳 AMS 第 1 盘打 01、02、29，第 2 盘打 03、04、12、23，第 3 盘独立打印 [28 号透明导光柱](../parts/28-light-guide.stl)。逐件核对[整机 BOM](../../production/BOM.xlsx)或[带图清单](../../production/BOM.html)。试片、备件与工装另列。

![象牙白外壳与四色装饰面板](../../docs/images/hardware/front-1.png)

**只缺屏托，直接打开 [29 号 OLED 加高托架补打工程](options/AB04-OLED-29.3mf)**，内含一件象牙白托架。也可使用[单件 STL](../parts/29-OLED-saddle.stl)，或在白壳、黑壳 AMS 第 1 盘选中底盖下方的细横梁。单色工程在第 3 盘。每台用一件。整机 BOM 和打印与试装表均在第 9 行列出该件。

![左侧为 29 号加高托架，右侧为屏幕背面装配](../../docs/images/hardware/support-1.png)

[单色试装与正式件](../../production/print/AB04-P2S.3mf)及[象牙白 AMS](../../production/print/AB04-P2S-AMS-White.3mf)采用同一套上壳。可选石墨黑 AMS 使用[经典盲槽上壳](../parts/options/classic/01-shell.stl)。

[背面](../../docs/images/hardware/rear-1.png) · [正面](../../docs/images/hardware/grille-1.png) · [水贴效果](../../docs/images/hardware/marked-1.png) · [可选 A4 水贴](../parts/options/AB04-markings.svg) · [合拢预览](../../production/assembly/AB04-3D.html#rear)

正面 8 道斜栅，背面 7 道斜栅和 3 个横孔。浅台阶、圆盖及「04」与上壳一起打印。15、19、21 试件带有对应的浅槽。试片可检查卡扣和接口，完整风栅须在 01 上检查。清除拉丝后，检查薄肋是否连贯。

**先试 OLED 屏窗。** 单色第 2 盘的 [00 试片](../parts/fit/00-fit-check.stl)左侧与白壳 01 共用开口轮廓，内口 23.20 × 12.40 mm，R0.80。大口朝外，对准亮屏并正视检查[四边和四角](../../docs/images/hardware/window-aa-1.png)。有效区按居中 21.76 × 10.88 mm 设计。试片无法校验高度，合盖前另量玻璃最高点，距外底应不超过 18.94 mm。名义余隙 0.26 mm，板组上抬后只余 0.11 mm。若碰到玻璃，勿强扣。[屏窗近照](../../docs/images/hardware/window-1.png) · [45° 亮边图](../../docs/images/hardware/window-45-1.png) · [屏框俯视](../../production/assembly/AB04-3D.html#oled)

**首次试装先打单色工程第 1 盘。** 右端上壳为向下开的 C 槽，底盖补齐下半孔。01 和 02、试件 19 和 20 分别配套使用。

**导光柱试装**　先打单色第 2 盘的 21 号，配 AMS 第 3 盘或单色第 6 盘的 28 号。两种壳色共用这一套试件。

![左为上下壳分开，中为合盖空孔，右为装好接头](../../docs/images/hardware/SMA-split.png)

图中蓝色用来区分底盖。装配视图默认显示白壳，可切换黑壳和单色。双击解压后的 AB04-3D.html 即可离线旋转模型或同时查看四个视图。「打印分盘」中的位置和朝向与工程一致，支撑和擦料塔以切片为准。

- **查看尾线**　装配视图或天线装配页中点「查看尾线」。拖动滑块，左端 IPEX 扣头会先竖直脱离焊接座，再与压线套、蓝色同轴线和右端 SMA 法兰一起移动。点「单独查看」可放大[完整尾线](../../docs/images/hardware/tail-0.png)。拆解位移仅用于观察。
- **天线装配**　滑动拆解时先移开[短棒天线](../../docs/images/hardware/right-1.png)，再上提 C 槽上壳。关闭「接头与压片」可检查合盖圆孔。直式短棒沿 SMA 接头轴线向右伸出，外露 48 mm，哑光黑棒身 Ø8 mm，SMA 公头采用[铜质六角螺母](../../docs/images/hardware/smahex-1.png)，示例对边 8 mm，对角约 9.24 mm。按此示意尺寸，整机总长约 142 mm，高度不变。尾线和天线均为外购件，不在打印盘内。
- **USB-C**　点「试插线头」后拖动滑块，查看包胶能否进入外层凹槽。关闭试插可分开上下壳检查[母座开孔](../../docs/images/hardware/usb-1.png)。

## 打印顺序

用 Bambu Studio **打开为工程**，保留打印盘与耗材分配。当前工程为 P2S，0.4 mm 喷嘴，纹理 PEI 板，AMS 第 3 盘用 Bambu PETG Translucent，其余盘预设 Generic PETG，0.20 mm 层高，3 道墙，Arachne 墙生成器。切片前按实机核对机型、板材、喷嘴和实际耗材。材料或机型不同请更换预设并重新切片。工程中没有已切片的打印任务。

| 工程 | 盘 | 零件与用途 | 预计用时 | 预计用料 |
|---|---:|---|---:|---:|
| 29 单件补打 | 1 | 仅 29 OLED 加高托架，与正式盘同件，无需重复打印 | 9 分 | 0.17 g |
| 单色 | 1 | 19、20、04，检查天线接头和合盖 | 35 分 | 7.89 g |
| 单色 | 2 | 21、22、15、16、00、12、23，试屏窗、USB-C、卡扣和键帽滑动 | 47 分 | 12.56 g |
| 单色 | 3 | 01、02、03、04、12、23、29，含 OLED 加高托架 | 85 分 | 29.82 g |
| 单色 | 4 | 18 量块两块、13、14、24、25、26、27 备用帽 | 15 分 | 1.93 g |
| 单色 | 5 | 17 桌托，已开支撑 | 30 分 | 5.66 g |
| 单色 | 6 | 28 加长导光件，单独换透明或乳白透光 PETG | 11 分 | 0.33 g |
| 白壳 AMS | 1 | 01 机甲上壳、02 底盖、29 OLED 加高托架，3 号象牙白 | 72 分 | 24.99 g |
| 黑壳 AMS | 1 | 01 经典上壳、02 底盖、29 OLED 加高托架，1 号石墨黑 | 67 分 | 25.74 g |
| 两版 AMS 共用 | 2 | 03 一体面板、04 红色压片、12 红帽、23 白帽 | 84 分 | 23.57 g |
| 两版 AMS 共用 | 3 | 28 透明导光柱一根，5 号 Bambu PETG Translucent | 13 分 | 0.32 g |

**AMS 换料顺序**　前两盘使用 1 号石墨黑、2 号蓝、3 号象牙白、4 号红。第 3 盘仅使用工程 5 号 Bambu PETG Translucent。四槽 AMS 打完前两盘再将任意一槽换成无色透光 PETG，发送第 3 盘时把 5 号映射到该槽。预览用淡蓝色标识透光件，实际使用无色料。若只缺导光柱，可直接选择第 3 盘。

**单色方案**　主体打第 3 盘，透明导光柱打第 6 盘。与 AMS 第 3 盘为同一零件，每台只需一根。第 4 盘的 18 号量块可作辅助校对。

**双排针焊接**　另开 [AB04-Solder.3mf](../../production/print/AB04-Solder.3mf)，一盘含 30 号定距条两件和 31 号底托一件，P2S 单色 PETG，无支撑，估算 36 分钟、7.77 g。按[焊接图解](../../production/assembly/AB04-Solder.html)完成定位，抽掉工装后再焊余下针脚。

**主板免胶安装**。将焊好的板组竖直放到底盖的四个托台上，八个带导入斜面的挡块限制平移。上盖四根柱限制抬升。每侧名义间隙 0.18 mm，上方 0.15 mm。试装确认 USB-C 不受侧力，关盖无预压。不要在托台上加胶层。[底盖蓝色限位示意](../../docs/images/hardware/seat-1.png)

**尾线固定**　20 试件和 02 底盖开有 3.40 × 2.00 mm 横孔。先在 20 上试穿 [HellermannTyton T18R 111-01910](https://www.hellermanntyton.co.uk/products/cable-ties-inside-serrated/t18r/111-01910) 黑色自锁扎带，2.5 × 100 mm。装机时横穿线桥松束两段同轴线，锁头靠前，剪平余尾。提起板组前剪开扎带。[扎带特写](../../docs/images/hardware/tie-1.png) · [3D 穿带方向](../../production/assembly/AB04-3D.html#tie)

**扣头防脱**　叠板前在 HMI 背面贴 5 × 5 mm 单面背胶软 EVA，向 USB-C 偏 0.50 mm，避开压线套。样例含胶厚 2.50 mm，净隙 2.32 mm，压缩 0.18 mm。先实测选厚，不能压弯板卡。[1∶1 纸样](../../production/assembly/EVA-fit.svg) · [泡棉特写](../../docs/images/hardware/eva-1.png)

**[29 号 OLED 加高托架](../../production/assembly/AB04-3D.html#support)**　支脚高 2.40 mm，横梁厚 1.40 mm，按 2.54 mm 高的 J2 塑胶座设计。装配前核对 OLED 下方两孔为 Ø2.15 mm、中心距 23.44 mm。托架两端短凸台插进屏板，横梁贴上板，跨过排针焊点。按提供的朝向打印，清除首层毛边。孔距、阻容或排线有干涉时勿强压。[OLED 背面](../../docs/images/hardware/oledback-0.png)

**双键**。两颗均用 B3F-1000，默认红帽 12 与白帽 23。孔 Ø9.8 / 5.4，帽 Ø9.4 / 5.0，单边间隙均为 0.20 mm。用 00 右侧双孔检查键帽侧隙。若刮壁，用 26 / 27 放至单边 0.30 mm。默认轴向余隙 0.20 mm，预压时先查叠高，再试 13 / 24 的 0.40 mm。松动过大可试 14 / 25 的零余隙，装后确认开关不会持续闭合。[双键近照](../../docs/images/hardware/reset-1.png)

**加长导光件**高 13.40 mm，出光端长 10.00 mm，宽肩长 11.20 mm。单色第 6 盘默认 Generic PETG，换料后按实际耗材选择预设，再切片。宽肩贴热床，勿将白壳的不透光白料用于导光件，只轻磨出光面。先用 21 号试装上壳试插，再从合盖后的 01 上壳外插入，宽肩沉入浅槽。装饰板周边少量薄可移胶固定，宽肩与灯珠均不粘。左起第二条斜栅槽做 C0.40 × 45° 倒角，四条相邻栅槽保留直边。[导光件剖面](../../docs/images/hardware/guide-1.png) · [灯效示意](../../docs/images/hardware/light-1.png)

用时及耗材来自 Bambu Studio 本地试切，AMS 第 2 盘含 31 次换料。四个工程共 13 盘均已生成测试刀路，只有桌托使用支撑。实际消耗随冲刷设置而变，未做实物试印。

## 右端试装

1. 核对双孔法兰 16 × 5.5 × 1.6 mm、孔距 12 mm、通孔 Ø2.5 mm、螺纹段前伸 8 mm。先空合 19 和 20，确认补口与两侧无硬碰。
2. 04 压片的 U 槽开口朝上，跨过尾端热缩套。两柱从背面插入法兰孔。法兰长边横置，螺纹朝外，将组合件放进底盖限位挡之间，接头落在补口的半圆内。
3. 理好尾线。对准导轨，将上壳从上往下合拢。上槽宽 10.4 mm，底盖补口宽 10.0 mm，左右各留 0.20 mm，上下留 0.24 mm。孔径 Ø6.9 mm，轴心高 10.2 mm。沉台 Ø12.4 mm，深 1.0 mm。
4. 检查卡扣、压片和接头能否就位，确认天线手拧到位时六角螺母不会碰到外壁。拆盖前先卸天线，松开卡扣后留意压片和同轴线。试片不包含整机走线空间，正式合盖前还要检查线圈。

## 左端 USB-C 试插

先打印单色工程第 2 盘的 21 和 22。两半合拢后，接缝为 0.20 mm，孔中心距壳底 7.00 mm。母座端面按内缩 1.35 mm 建模，开口外缘设 0.30 mm 导入倒角。

| 位置 | 参考实物外形 | 壳体开口 | 单边间隙 |
|---|---|---|---|
| 内层母座 | 8.95 × 3.30 mm | 9.55 × 3.90 mm，R1.75 | 0.30 mm |
| 外层线头包胶 | 15.00 × 7.60 mm | 15.60 × 8.20 mm，R2.30 | 0.30 mm |

以上为设计值。将实板放到设计高度，用实际线头确认能插到底、拔出顺畅，插拔时不会顶起外壳。若母座高度、伸出量或包胶不同，请先核对实物尺寸，再打印配套的 01 和 02。

单件 STL 均为毫米，已按打印方向摆放。上壳外表面朝下，底盖卡扣和补口向上，压片双柱向上。若没有 AMS，面板用 03-unified-plate.stl 一片成型。

## 重新生成

先按[重建与检查说明](../BUILD.md)生成壳体 STL、面板色区、工装和 AB04.glb，再从仓库根目录执行以下命令。脚本默认使用 macOS 版 Bambu Studio。自定义安装路径可用 `BAMBU_CONTENTS` 指定应用包的 Contents 目录。

```sh
python3 hardware/bambu/build.py --slice
python3 hardware/bambu/solder.py
python3 hardware/preview/pack.py
```

第一条生成单色、黑壳 AMS、白壳 AMS 和 29 号补打四个工程并离线试切，更新 `estimates.json`。第二条生成焊接工装工程并单独试切。第三条重建 3D 预览与间隙表。预览的分盘页包含单色、两种 AMS 配色和 29 号补打盘，工装布局请在 Bambu Studio 单独打开。

只检查已有 3MF 时，分别运行 `python3 hardware/bambu/build.py --verify-only` 和 `python3 hardware/bambu/solder.py --verify-only`。
