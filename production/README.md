# AirBridge AB-04 · Prototype build kit

**One ivory enclosure, one HMI-04D interface board.** This folder contains the files for a first article. Mechanical fit and radio performance inside the assembled unit still need physical verification. The ESP32 development board and display are purchased parts. Firmware and device credentials are separate.

## Build order

| Step | File | What to do |
|---|---|---|
| 1. Buy parts | [Bill of materials](BOM.xlsx) · [Illustrated list](BOM.html) | Check the WROVER-IE board, OLED pin order and two-hole SMA flange against the actual parts. |
| 2. Check dimensions | [PCB drawing](pcb/AB-04-1to1.svg) · [SMA template](assembly/SMA-fit.svg) | Print at 100% scale. Check the calibration marks before comparing hole positions. |
| 3. Order the PCB | [HMI-04D Gerber and drills](pcb/HMI-04-JLC-Gerber.zip) | Send this inner ZIP to the board house. Two layers, FR-4, 1.60 mm, 1 oz copper. Review the routed outline and plated holes. |
| 4. Test fit | [Single-color project](print/AB04-P2S.3mf) | Plate 1 checks the antenna end. Plate 2 checks the USB-C plug, screen, clips and buttons. |
| 5. Print one case | [Ivory AMS project](print/AB04-P2S-AMS-White.3mf) | Use plates 1–3. For a single-color case use plates 3 and 6 of the single-color project instead. |
| 6. Solder | [6 mm jig](print/AB04-Solder.3mf) · [Soldering guide](assembly/AB04-Solder.html) | Print two spacers and one cradle on the jig plate. Measure the clear PCB gap at all four corners before completing the joints. |
| 7. Assemble | [Interactive model](assembly/AB04-3D.html) · [Section drawing](assembly/AB04-section.png) · [EVA template](assembly/EVA-fit.svg) | Check the cable, screen clearance and button travel. Attach the antenna before power-up. |

Open each 3MF as a **project** in Bambu Studio. The profiles target a P2S with a 0.4 mm nozzle, textured PEI and 0.20 mm layers. Verify printer, build plate and filament before slicing. AMS plates 1 and 2 use graphite, blue, ivory and red PETG. Plate 3 uses translucent PETG for the light guide. Remap filament 5 to the loaded slot. For single-color plate 6, select your translucent filament before slicing.

Keep the extracted folders together and open the HTML files locally. The offline drawings and BOM use Chinese labels. In the exported ZIP, run `shasum -a 256 -c SHA256SUMS` from the extracted `AB04` directory on macOS, or `sha256sum -c SHA256SUMS` on Linux.

## 中文打样说明

1. **采购与核对**　按 [BOM](BOM.xlsx) 备料，用原尺寸纸样核对主板、屏幕、天线法兰。主板选微雪 WROVER-IE N16R8。屏幕从元件面看，左到右为 GND、3V3、SCL、SDA。
2. **PCB 下单**　只把 [嘉立创 Gerber 压缩包](pcb/HMI-04-JLC-Gerber.zip) 交给板厂。双层 FR-4，板厚 1.60 mm，铜厚 1 oz。先检查板框缺口、50 个器件孔与 38 个接地过孔。
3. **先试装，再打印**　[单色工程](print/AB04-P2S.3mf) 第 1、2 盘试两端。正式件选[象牙白 AMS](print/AB04-P2S-AMS-White.3mf) 的 1、2、3 盘，或单色的 3、6 盘。每台共 8 件，含 29 号屏托。28 号导光柱单独换透光 PETG。
4. **叠板焊接**　先断电扣好天线尾线。用[工装](print/AB04-Solder.3mf)控制两板净距 6.00 mm，按[焊接图解](assembly/AB04-Solder.html)复测四角，最后焊屏。合盖前检查玻璃、按键回弹和 USB-C 插拔，接好天线再通电。

本包用于首件试制。样机的裸板音频已有实测，外壳装配及合盖后的射频表现仍待验证。
