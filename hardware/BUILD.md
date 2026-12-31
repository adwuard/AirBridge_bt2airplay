# Rebuild the AB-04 hardware

[Ready-to-use files](../production/README.md) · [Wiring and assembly](../docs/hardware.md) · [中文装配手册](README.md)

## Package the current design

Run these commands from the repository root with Python 3.10 or newer. The packaging tool uses only the standard library.

```sh
python3 tools/production.py
python3 tools/production.py --check
```

The result is `outputs/AB04-production.zip`. It contains 16 files from [production/](../production/) and a SHA-256 manifest. The script checks local links, nested archives and file contents. With unchanged inputs it writes the same bytes on every run. The ZIP stays out of Git.

Only [HMI-04-JLC-Gerber.zip](../production/pcb/HMI-04-JLC-Gerber.zip) goes to the PCB manufacturer. The outer ZIP also contains assembly instructions, a BOM and unsliced print projects.

## Verify a rebuild

The design was checked with Python 3.13. Set up a separate environment on macOS or Linux. Leave Python assertions enabled.

```sh
python3.13 -m venv .venv
source .venv/bin/activate
python -m pip install -r hardware/requirements.txt
python tools/rebuild.py
```

This creates a temporary copy, rebuilds the parts, diagrams, reference board and interactive viewer, then compares 39 outputs with the checkout. The comparison includes the contents of the faceplate 3MF, ignoring ZIP timestamps. It checks the Gerber against the pad layout, reads the LCEDA project and saved DRC results, verifies the back QR code and checks all 14 print plates against the regenerated geometry. It does not require a printer or Bambu Studio.

Mesh ordering and compression can vary by toolchain. The reference run used Python 3.13.17, NumPy 2.6.0rc1, manifold3d 4.0.0, gerbonara 1.6.3, kiutils 1.4.8, segno 1.6.6, Shapely 2.2.0, Pillow 13.0.0 and zxing-cpp 3.2.2. Review differences before replacing a fabrication file.

## Edit the design

| Change | Source | Result |
|---|---|---|
| Enclosure, OLED saddle and jig | [model.py](case/model.py), [jig.py](case/jig.py), [colors.py](case/colors.py) | [Parts](parts/), [fit checks](parts/fit/), [jig](parts/jig/), [alternatives](parts/options/) and [faceplate regions](parts/plate-regions/) |
| Print plates | [build.py](bambu/build.py), [solder.py](bambu/solder.py) | [Main projects](../production/print/) and [optional projects](bambu/options/) |
| Interface board | [LCEDA project](pcb/LCEDA/AirBridge-AB04.epro2), [routing reference](pcb/board.py), [outline](pcb/hmi_shape.py) | [Gerber](../production/pcb/), [reference KiCad PCB](pcb/HMI-04.kicad_pcb) and [pad table](pcb/wiring.csv) |
| 3D viewer and clearances | [export.py](case/export.py), [templates](preview/), [pack.py](preview/pack.py) | [Offline viewer](../production/assembly/AB04-3D.html) and [clearance table](preview/AB04-gaps.csv) |

**Write changed geometry deliberately.** Save your edits first. `python tools/rebuild.py --write` replaces the generated part files, reference KiCad board, pad table, templates for printing, clearance data and viewer. Intermediate GLB files go under `.work/ab04/models/`. It preserves the native EDA projects, manufacturing Gerber, Bambu projects, BOM, screenshots and assembly instructions.

For a mechanical change, use the following sequence to refresh the plates and the viewer. The first command writes the geometry. The next two require Bambu Studio on macOS. Set `BAMBU_CONTENTS` if its application bundle is in a custom location. Trial slicing and G-code stay in `.work/ab04/`.

```sh
python tools/rebuild.py --write
python hardware/bambu/build.py --slice
python hardware/bambu/solder.py
python hardware/preview/pack.py
python tools/rebuild.py
python tools/production.py
```

For a PCB change, keep the [editable project](pcb/LCEDA/README.md) and mechanical references aligned. Run `python hardware/pcb/jlc_project.py .work/new-pcb` to create a fresh directory project if needed. Refill copper, check nets, run DRC and export the manufacturing ZIP in LCEDA. Update the project copies, [checks.json](pcb/LCEDA/checks.json) and single Gerber together. `python hardware/pcb/board_mesh.py` generates the PCB model locally. `python hardware/pcb/check_jlc.py` renders PCB proofs under `.work/ab04/`.

Update the BOM, print estimates and assembly illustrations when their inputs change. Use the offline viewer to export the section drawing. To render a new product image, install Mitsuba 3 and run `python hardware/case/render.py front 1560 96 1`. The last argument selects ivory (1) or graphite (0). Product views go to [docs/images/hardware/](../docs/images/hardware/), jig views to [production/assembly/](../production/assembly/).

## 中文速查

- **拿现成资料打样**　运行 `python3 tools/production.py`，解压 `outputs/AB04-production.zip`。板厂只需里面的 Gerber 压缩包。
- **核对复刻结果**　按上方步骤安装依赖后运行 `python tools/rebuild.py`。工具在临时目录重建并对比 39 个文件，不会覆盖工作区。四个机身工程与焊接工装共 14 盘。
- **改设计**　`--write` 会覆盖生成的零件、参考板、纸样、间隙表和离线预览。打印工程还需用 Bambu Studio 重新生成。嘉立创工程须重新覆铜、跑 DRC、导出 Gerber。BOM 和装配说明需人工核对。完成后重新验证并打包。
