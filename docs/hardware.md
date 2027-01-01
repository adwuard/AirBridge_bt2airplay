# AB-04 wiring and assembly

[Project overview](../README.md) · [Production files](../production/) · [Flash a bare board](setup.md) · [Illustrated assembly in Chinese](../hardware/README.md)

**Test playback before printing the case.** The bare ESP32 board can run both firmware variants. The enclosure, OLED and HMI-04D board are prototype designs awaiting a full fit and radio test. The pictures below are CAD renders.

![AB-04 with the USB-C connector on the left and the external antenna on the right](images/hardware/right-1.png)

## Get the build files

Download the [prototype kit](../production/) with the checkout. Run `python3 tools/production.py` at the repository root to create a portable ZIP. If you use a different slicer, see the [individual parts](../hardware/parts/) and [fit samples](../hardware/parts/fit/). To change the design, see [Rebuild the hardware](../hardware/BUILD.md).

## What to buy

| Part | Specification used in the design |
|---|---|
| ESP32 board | Waveshare ESP32-DEV-KIT-WROVER-IE, N16R8, without presoldered headers |
| Antenna | 2.4 GHz external antenna and a matching IPEX to two-hole SMA flange cable |
| Display | 3.3 V SSD1306, 128 × 64 pixels, four-pin I²C, address `0x3C` or `0x3D` |
| Interface board | [HMI-04D](../hardware/pcb/LCEDA/), two layers, 65.5 × 30 × 1.6 mm |
| Buttons | Two normally open Omron B3F-1000 switches |
| Headers | Two rows of 19 pins, 2.54 mm pitch, 25.4 mm between rows |

Use the [illustrated parts list](../production/BOM.html) or [spreadsheet](../production/BOM.xlsx) to check the remaining hardware. Download the repository before opening HTML files so related images stay together.

## Connect the display and buttons

With the component side facing up and USB-C on the left, the four display pads on J2 read **GND, 3V3, SCL, SDA** from left to right. Check the labels on the actual display before soldering. Modules with the same screen dimensions can have a different pin order.

| HMI-04D | ESP32 connection | Function |
|---|---|---|
| J2.1 | GND | Display ground |
| J2.2 | 3V3 | Display power |
| J2.3 | GPIO22 | I²C clock |
| J2.4 | GPIO21 | I²C data |
| SW1, red | GPIO26 to GND | Same controls as BOOT / IO0 after startup |
| SW2, white | EN to GND | Restart with settings preserved |

The built-in RGB LED uses GPIO27. With 0.3.x firmware, tap the red button to turn OLED pages or double-tap it on an overview page for a playback test. Without a screen, a single tap opens pairing. The **TAP PAIR** and **5S WI-FI** markings describe older firmware. Check [buttons and LED patterns](setup.md#buttons-and-troubleshooting) before changing networks. SW2 is wired directly to EN and always performs a hardware reset.

[PCB artwork](../hardware/pcb/LCEDA/proof.png) · [Schematic](../hardware/pcb/LCEDA/sch.png) · [Gerber and drill files](../production/pcb/HMI-04-JLC-Gerber.zip) · [Connectivity checks](../hardware/pcb/LCEDA/checks.json)

## Print and fit the parts

![AB-04 assembly with the OLED, HMI-04D board and ESP32 separated](images/hardware/open-1.png)

1. **Check the openings.** Use plates 1 and 2 in the [single-color print project](../production/print/AB04-P2S.3mf) to try the SMA flange, USB-C plug, clips and buttons. Use the [display coupon](../hardware/parts/fit/00-fit-check.stl) to check the screen edges. Keep the C-slot shell and matching base together.
2. **Print the case.** In the [ivory AMS project](../production/print/AB04-P2S-AMS-White.3mf), plate 1 holds the shell, base and OLED saddle. Plate 2 holds the faceplate, antenna clamp and two button caps. Plate 3 uses translucent PETG for the light guide. [Plate map](../hardware/bambu/README.md)
3. **Stack the boards.** Disconnect power and attach the antenna cable before stacking. Use the [soldering jig](../production/print/AB04-Solder.3mf) to maintain a **6.00 mm clear gap** between the two PCBs. Check all four corners before soldering the remaining pins. Mount the OLED last. [Soldering diagrams](../production/assembly/AB04-Solder.html)
4. **Check the fit.** Install the antenna flange and route the cable clear of both switches. Check the glass height and verify that both buttons return freely. Stop if the lid presses on the OLED. Attach the antenna before applying power. Repeat the [channel test](setup.md#choose-speakers-and-play-audio) and compare the Wi-Fi signal with the bare board.

For a closer look, download the [interactive assembly](../production/assembly/AB04-3D.html) and open it locally. The controls **查看尾线** and **试插线头** show the antenna cable and the USB-C plug. The [section drawing](../production/assembly/AB04-section.png) shows clearances through the stack.
