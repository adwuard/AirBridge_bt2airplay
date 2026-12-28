# AB-04 硬件重建与检查

仓库已包含 3MF、STL、Gerber、GLB 和离线网页。使用现有文件可以直接从[装配手册](README.md)开始。以下命令供修改设计时使用，工作目录均为仓库根目录。

## 环境

本版用 Python 3.13 验证。下列命令适用于 macOS 或 Linux，建议在单独的工作分支上重建。

```sh
python3.13 -m venv .venv
source .venv/bin/activate
python -m pip install -r hardware/requirements.txt
```

## 检查现有文件

```sh
python hardware/pcb/check.py
python hardware/pcb/check_jlc.py
python hardware/bambu/build.py --verify-only
python hardware/bambu/solder.py --verify-only
```

- `check.py` 回读 KiCad、Gerber 和钻孔，比较结构模型的 38 个排针孔、4 个 OLED 孔和 8 个按键孔。它也会核对两份 Gerber 压缩包是否一致。
- `check_jlc.py` 将单文件工程与已保存的原理图、PCB 检查记录逐脚比对，读取两层覆铜和接地过孔，并重绘 [正反面图](pcb/LCEDA/proof.png) 以核验二维码。改板后要先在嘉立创 EDA 中重跑 DRC、更新检查记录和导出文件。
- 两条 `--verify-only` 命令按 STL 检查已打包的模型、位置、耗材和盘名。它们无需安装 Bambu Studio，也不生成 G-code。请勿用 Python 优化模式运行，检查脚本使用了 `assert`。

## 重建外壳和离线预览

```sh
python hardware/case/model.py
python hardware/case/jig.py
python hardware/case/colors.py
python hardware/case/detail.py
python hardware/case/export.py
python hardware/case/markings.py
python hardware/case/eva_template.py
```

`model.py` 输出白壳和单色版的 [机甲上壳](case/01-shell.stl)，另为黑壳 AMS 输出 [经典上壳](case/classic/01-shell.stl)。脚本会检查两侧贯通风口、槽底与卡扣内槽及 USB-C 开口的距离。两版共用底盖、面板和内部器件。白壳另查玻璃至屏框间隙、AA 正投影和偏离法线 45° 以内的视线。像素节距和开口尺寸集中在 model.py 中。

以上步骤依次生成外壳与试装件、焊接工装、面板分色、法兰纸样、GLB、[可选水贴](AB04-markings.svg)和 [EVA 定位纸样](EVA-fit.svg)。建模以毫米为单位，GLB 使用米。模型从 [screen.raw](case/screen.raw) 读取 OLED 示例画面。

若改了零件或摆盘，先按[分盘说明](bambu/README.md)用 macOS 版 Bambu Studio 重建三个外壳工程、[29 号单件工程](bambu/AB04-OLED-29.3mf)和焊接工装。试切结果写入 `.work/ab04/`，单色、AMS 及 29 号补打盘的时间和用料写入 [estimates.json](bambu/estimates.json)。最后生成预览。

```sh
python hardware/preview/pack.py
```

该命令读取 GLB、STL 和分盘数据，计算板组偏移下的间隙，更新 [AB04-3D.html](AB04-3D.html) 与 [AB04-gaps.csv](AB04-gaps.csv)。网页生成后可在本地打开。修改交互界面请编辑 [preview/](preview/) 中的模板、样式和脚本。

如需重新渲染整机，另装 Mitsuba 3。示例参数依次为视角、宽度、每像素采样数和配色编号，默认配色 1 为象牙白，0 为石墨黑。下方命令将覆盖 `hardware/front-1.png`。

```sh
python -m pip install 'mitsuba>=3.10,<4'
python hardware/case/render.py front 1560 96 1
python hardware/case/render.py grille 1550 78 1
python hardware/case/render.py rear 1480 72 1
python hardware/case/render.py marked 1550 78 1
python hardware/case/render.py window 1050 55 1
python hardware/case/render.py window-aa 1050 55 1
python hardware/case/render.py window-45 1050 55 1
python hardware/case/render.py support 1310 62 1
python hardware/case/render.py tie 1170 60 1
python hardware/case/render.py eva 1350 64 1
```

## 修改上板

在[嘉立创 EDA 工程](pcb/LCEDA/README.md)修改时，请保持板框、网络、孔位与 [board.py](pcb/board.py)、[hmi_shape.py](pcb/hmi_shape.py) 一致，丝印和二维码数据位于 [legend.py](pcb/legend.py)。需要从参数重新导出参考板、焊盘表、纸样或生成新的嘉立创目录工程时，运行以下命令。

```sh
python hardware/pcb/board.py
python hardware/pcb/template.py
python hardware/pcb/jlc_project.py .work/new-pcb
```

最后一条将工程写入 `.work/new-pcb/AirBridge-AB04/`，若已有同名工程会停止。打开新工程重新覆铜、检查网络并运行 DRC。确认无误后，再更新 [目录工程](pcb/LCEDA/AirBridge-AB04/)、[单文件工程](pcb/LCEDA/AirBridge-AB04.epro2)、[检查记录](pcb/LCEDA/checks.json) 和 [嘉立创生产包](pcb/LCEDA/HMI-04-JLC-Gerber.zip)。同步更新 [Gerber 副本](pcb/HMI-04-Gerber.zip) 和 [分层文件](pcb/gerbers/)，重跑检查后用 `python hardware/pcb/board_mesh.py` 更新裸板 GLB。
