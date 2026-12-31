# AirBridge AB-04

**English** · [简体中文](README.zh-CN.md)

Play music from a phone on one or two HomePods, even if the phone has no AirPlay support. Pair it with AirBridge like a Bluetooth speaker. A single ESP32 receives Bluetooth Classic audio (A2DP) and streams it over Wi-Fi to compatible AirPlay receivers. Once configured, the bridge runs without a computer.

[Build your first bridge](docs/setup.md) · [Preview the controls](#explore-the-controls) · [Audio measurements](docs/audio.md) · [Build kit](production/) · [Rebuild from source](hardware/BUILD.md)

![CAD render of AirBridge AB-04 with a USB-C port, OLED display, pairing button and external antenna](docs/images/hardware/front-1.png)

## Choose your firmware

Both builds use the same audio path. Choose **Standalone** for a local web interface or **Tuya** for device management in the Tuya Smart app.

| | [Standalone](standalone/) | [Tuya](tuya/) |
|---|---|---|
| Wi-Fi setup | Temporary hotspot and browser | Bluetooth LE onboarding in Tuya Smart |
| Controls | Local web page with a four-character code | AirBridge Audio MiniApp, phone priority, auto-reconnect and playback controls |
| Speakers | One stereo target or separate left and right targets | Same options, with a visual speaker picker |
| Build | ESP-IDF 6.0.1 | ESP-IDF 5.4 and TuyaOpen Core, Node.js 22 for the panel |
| Credentials | No cloud account required | Tuya product, linked panel and a unique license per board |

**Start with a bare board.** The prototype uses a Waveshare ESP32-DEV-KIT-WROVER-IE (N16R8). Use an original ESP32 with Bluetooth Classic and PSRAM. The ESP32-S3 lacks Classic Bluetooth. Connect the 2.4 GHz antenna before powering the external-antenna board. The display and button board are optional for the first test.

## First playback

1. **[Flash one build and join Wi-Fi](docs/setup.md).** Connect the ESP32 to a 2.4 GHz network that lets it reach the speakers. In the Tuya build, look for **AB04** during onboarding. Once added, open **AirBridge** from the app home screen.
2. **Test the speaker first.** Save one speaker, lower its volume, pause your phone and double-tap **BOOT / IO0**. Standalone plays a six-second test tone. Tuya plays alternating left and right voice cues. Both tests work without a paired phone.
3. **Pair your phone.** With no phone connected, tap **BOOT** once. Select **AirBridge** in the phone’s Bluetooth settings within 120 seconds, then start playback.
4. **Add a second speaker.** Pause playback, select two distinct targets, assign L and R, and save. Run the channel test from the web page or MiniApp. You should hear left, right, left, right. Swap channels if they are reversed.

> To reboot, use **EN / RESET**. Holding BOOT for five seconds and releasing it in Tuya audio mode requests a cloud unbind and clears the Wi-Fi configuration.

## Explore the controls

![AirBridge Audio offline demo showing dual speakers, right-channel selection and the illustrated device guide](docs/images/panel.png)

Download the repository and open [tuya/panel/preview.html](tuya/panel/preview.html) in a browser. The self-contained demo uses simulated devices and plays no audio. The current UI is in Simplified Chinese. Tap **L** or **R** to choose a speaker, **保存音箱** to save, **声道测试** to test the channels, or the book icon for the device guide.

The MiniApp manages up to eight paired phones, with one active audio source. Playback controls require AVRCP support on the connected phone. **Pause** sends a command to the phone. **Stop forwarding** ends the speaker stream and can leave the phone playing.

## What we tested

- **One HomePod.** In a 93.3-second standalone run, the ESP32 sent 11,692 audio packets with no final send failures. This measures the sender. See the [two test runs and buffer trace](docs/audio.md) for conditions and limits.
- **Two HomePods.** A listening test confirmed separate left and right output. AirBridge opens two classic AirPlay (RAOP) sessions with shared timestamps. Each speaker buffers independently. The acoustic offset is unmeasured, and native AirPlay 2 group synchronization is unsupported.
- **Tuya 0.2.0.** The prototype completed BLE onboarding, activation, restart recovery and MQTT connection. The cloud received data points 103–114. Paired phone and speaker records survived the firmware migration. The published panel opened in the mobile app.
- **Still to test.** A real phone command and acknowledgment over DP 101–102, extended dual-speaker playback with cloud controls active, and radio performance inside the assembled enclosure.

The audio queue targets 1.2 seconds of prebuffering. Total playback latency also depends on session setup and speaker buffering. Use a trusted LAN because the RAOP audio stream is unencrypted. Audio stays local. Tuya receives device status and phone and speaker display names.

## Build the enclosure

**[Start with the prototype kit](production/).** The folder contains the BOM, one PCB fabrication ZIP, three print projects and offline assembly guides. Run `python3 tools/production.py` to package it as `outputs/AB04-production.zip` with SHA-256 checksums.

| AB-04 enclosure | HMI-04D display and buttons |
|:---:|:---:|
| ![Exploded view of the enclosure, OLED, daughterboard and ESP32](docs/images/hardware/open-1.png) | ![Both sides of the HMI-04D board with pin and switch locations](hardware/pcb/LCEDA/proof.png) |
| [Interactive 3D model](production/assembly/AB04-3D.html) · [Print projects](production/print/) | [PCB order files](production/pcb/) · [Soldering jig](production/assembly/AB04-Solder.html) |

Start with the [English wiring and assembly guide](docs/hardware.md). Check the [bill of materials](production/BOM.xlsx) and print the [fit coupon](hardware/parts/fit/00-fit-check.stl) before printing the full shell. Verify the OLED window and USB-C clearance. Use the jig to hold the boards **6 mm apart** when soldering the two rows of 19 pins. The pictures are design renders. Download HTML files to view them locally.

[Individual parts](hardware/parts/) · [Editable PCB](hardware/pcb/LCEDA/) · [Rebuild and verify](hardware/BUILD.md) · [Detailed assembly in Chinese](hardware/README.md)

## Develop and test

Run these commands from the repository root with Python 3, Git, a C compiler, Node.js 22 and npm. The audio tests use loopback networking. No board or physical speaker is required.

```sh
python3 -m unittest -v standalone.tests.test_direct
sh tuya/tools/bootstrap.sh
(cd tuya/panel && npm ci --ignore-scripts && npm run check)
sh tuya/tools/test.sh
```

| Follow a signal | Source |
|---|---|
| Audio | [A2DP input](standalone/main/source.c) → [PCM queue](standalone/main/buffer.c) → [RAOP sender](standalone/main/raop.c) |
| Panel controls | [Ray UI](tuya/panel/src/pages/home/) → [14 data points](tuya/dps.json) → [firmware dispatcher](tuya/firmware/main/dp.c) |
| Provisioning | [USB license writer](tuya/tools/provision.py) → [BLE adapter](tuya/firmware/port/ab_ble.c) → [TuyaOpen client](tuya/firmware/main/cloud.c) |

AirBridge is an independent prototype. No Apple endorsement or MFi certification is claimed. See [third-party notices](standalone/NOTICE), the [font license](standalone/OFL-1.1.txt) and [offline demo licenses](tuya/panel/notices/).
