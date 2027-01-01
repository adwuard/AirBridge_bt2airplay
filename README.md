# AirBridge AB-04

**English** · [简体中文](README.zh-CN.md)　/　[Setup](docs/setup.md) · [Audio tests](docs/audio.md) · [Build kit](production/) · [Development](docs/development.md)

**Play Bluetooth audio on one or two AirPlay speakers.** Pair an Android phone, tablet or laptop with AirBridge like a Bluetooth speaker. The ESP32 receives the audio over Bluetooth Classic and sends it over your home Wi-Fi. Once configured, it runs on USB power without a computer.

![AB-04 design render showing the OLED, red control button, USB-C port and antenna](docs/images/hardware/front-1.png)

| Source | Bridge | Output |
|---|---|---|
| Bluetooth Classic · A2DP | ESP32-WROVER-IE · PCM buffer | One stereo AirPlay receiver |
| Same input | Separate left and right audio with a shared clock | Two independently selected receivers |

## Start with a bare board

The prototype uses a **Waveshare ESP32-DEV-KIT-WROVER-IE, N16R8**. Connect its 2.4 GHz antenna before power-up. You need Bluetooth Classic and PSRAM, so the ESP32-S3 is unsuitable. You can test with BOOT alone, then add the display and buttons later.

| Choose a build | [Standalone](docs/setup.md#standalone) | [Tuya firmware 0.4.0](docs/setup.md#tuya) |
|---|---|---|
| Setup | Temporary hotspot and four-character web code | BLE onboarding in Tuya Smart |
| Controls | Browser on the local network | AirBridge Audio MiniApp 0.4.3 |
| Requirements | ESP-IDF 6.0.1, no account | ESP-IDF 5.4, TuyaOpen Core, linked product and one license per board |
| Audio | Single stereo or dual mono, channel test and swap | Same audio path plus phone management and session history |

1. [Build and flash one variant](docs/setup.md). Keep the board and speakers on the same trusted LAN. The receivers must allow classic AirPlay over UDP without a password.
2. **Turn down both speakers.** AirBridge forwards Bluetooth audio at unity gain. Select one receiver or assign two different receivers to L and R. Save and run the six-second channel test.
3. Open pairing, then select **AirBridge** as your Bluetooth media output within two minutes. [If playback is silent](docs/audio.md#diagnose-a-dropout), check the phone connection and the speaker path separately.

## AirBridge Audio

The panel follows the Tuya Smart app language each time it opens or returns to the foreground. Chinese locales use Simplified Chinese. Other languages default to English. If the app language is unavailable, the panel checks the phone language. Phone and speaker names stay as you entered them.

![AirBridge Audio in English showing dual speakers, right-channel selection and the interactive guide](docs/images/panel-en.png)

| In the MiniApp | What you can do |
|---|---|
| Bluetooth | Remember up to eight phones, choose a preferred phone, switch sources, forget a phone or disable automatic reconnection. One source plays at a time. |
| Speakers | Tap L or R to discover receivers. Save the pair, swap channels or play the voice test. |
| Playback | Play, pause and skip tracks on AVRCP-capable phones. Stopping the bridge stream can leave the phone playing. |
| Guide | Tap the device illustration to find the controls, check LED patterns and walk through onboarding. |

**Try it offline.** Run `make preview` with Node.js 22 and npm, then open `tuya/panel/preview.html`. The silent demo follows your browser language. Use **English** or **简体中文** to switch languages without losing your place. [English walkthrough](docs/setup.md#choose-speakers-and-play-audio) · [Illustrated user guide](tuya/GUIDE.md) · [Panel source](tuya/panel/)

## Reading the audio charts

![Simulated bitrate and input buffer. The eighth visible sample has a high bitrate but only 125 ms of audio left.](docs/images/quality.svg)

In this **simulated session**, the eighth bar reads **1,590 kbps** and the buffer falls to **125 ms**. The output rate is above average, yet a short pause in Bluetooth input could exhaust the queue. Tap **Simulate trends** in the demo to inspect these samples.

- **Overview** groups original packets by how late the ESP32 handed them to its local socket. The 8 ms line marks the start of the orange range. Red begins at 16 ms. This measures sender timing only. It cannot tell when the speaker played the packet.
- **Trends** show bitrate, buffer, Wi-Fi signal and send failures. The bitrate line is the sample mean. Red failure bars flag increases since the preceding sample.
- **History** retrieves up to 12 completed sessions from device RAM since boot. The board counts locally and sends summaries every five minutes during playback, on stop and on request.

[How the measurements work](docs/audio.md#packet-delay-distribution) · [DP 101–114](tuya/PROTOCOL.md) · [Chart data source](tools/chart.cjs)

## On the device

| Playback | QoS | Send delay |
|:---:|:---:|:---:|
| ![Playback screen](tuya/panel/src/art/oled_streaming.png) | ![Rate and buffer](tuya/panel/src/art/oled_qos.png) | ![Delay histogram](tuya/panel/src/art/oled_delay.png) |

With the OLED attached, tap **BOOT** or the **red button** to move, hold for about a second and release to select, or hold for 2.4 seconds and release to go back. A cyan flash indicates streaming. Double flashes indicate a failed send in red or an input underrun in amber. [Button guide](docs/setup.md#buttons-and-troubleshooting) · [Offline OLED simulator](docs/development.md#offline-previews)

## Build the enclosure

| AB-04 enclosure | HMI-04D interface board |
|:---:|:---:|
| ![Exploded design render](docs/images/hardware/open-1.png) | ![PCB front and back](hardware/pcb/LCEDA/proof.png) |
| [Assembly](docs/hardware.md) · [Print projects](production/print/) | [Gerber and drills](production/pcb/) · [Editable design](hardware/pcb/LCEDA/) |

Start with the [BOM](production/BOM.xlsx) and [fit coupon](hardware/parts/fit/00-fit-check.stl). Check the display window, USB plug and antenna flange before printing the full case. Run `make production` for the [prototype kit](production/) with assembly guides and SHA-256 checksums. Mechanical fit and radio performance in the closed case still need verification.

## Compatibility and privacy

Two HomePods played separate left and right prompts in listening tests. AirBridge opens two classic RAOP sessions and [primes both receivers before playback](docs/audio.md#stereo-startup-in-033). Each buffers independently. Acoustic offset is unmeasured and native AirPlay 2 group sync is unsupported.

Audio stays on the LAN and the RAOP stream is unencrypted. Tuya receives status, statistics and phone and speaker display names. Keep credentials off GitHub. [Test results and limits](docs/audio.md) · [Source map and build commands](docs/development.md)

Independent prototype. No Apple endorsement or MFi certification is claimed. [Notices](standalone/NOTICE) · [Font license](standalone/OFL-1.1.txt) · [Demo licenses](tuya/panel/notices/)
