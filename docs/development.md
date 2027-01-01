# Building AirBridge from source

[Overview](../README.md) · [First flash](setup.md) · [Audio tests](audio.md) · [Hardware rebuild](../hardware/BUILD.md)

All commands below run from the repository root. Run `make` for the target list. No target writes to a board, provisions credentials or publishes a MiniApp.

## Source map

| Area | Start here |
|---|---|
| Bluetooth and audio | [A2DP input](../standalone/main/source.c) → [PCM queue](../standalone/main/buffer.c) → [RAOP transport](../standalone/main/raop.c) |
| Board UI | [Buttons and screen state](../standalone/main/controls.c) · [OLED driver](../standalone/main/oled.c) · [RGB LED](../standalone/main/status_led.c) |
| Local controls | [Web UI](../standalone/main/index.html) · [Settings](../standalone/main/settings.c) |
| Tuya | [BLE adapter](../tuya/firmware/port/ab_ble.c) · [Cloud connection](../tuya/firmware/main/cloud.c) · [License writer](../tuya/tools/provision.py) |
| App control | [Ray UI](../tuya/panel/src/pages/home/) → [DP schema](../tuya/dps.json) → [Dispatcher](../tuya/firmware/main/dp.c) |
| Statistics | [Session counters](../standalone/main/analytics.c) → [Wire format](../tuya/PROTOCOL.md) → [Panel decoder](../tuya/panel/src/devices/bridge.ts) → [Charts](../tuya/panel/src/pages/home/charts.tsx) |
| Mechanical and PCB | [Design sources and parts](../hardware/) · [Fabrication inputs](../production/) |

Keep the two firmware projects side by side. The [Tuya build](../tuya/firmware/main/CMakeLists.txt) compiles shared files from `standalone/main` with `AIRBRIDGE_TUYA`. The [local build](../standalone/main/CMakeLists.txt) embeds the web page. The Tuya IDE alias `tuya/source/miniapp` points to `tuya/panel`. Edit the latter.

## Offline previews

| Command | Requirements | Open locally |
|---|---|---|
| `make preview` | Node.js 22, npm, network on first install | `tuya/panel/preview.html` |
| `make oled` | Python 3 and a C11 compiler | `outputs/AirBridge-OLED.html` |
| `make guide` | Python 3 and Pandoc | `outputs/AirBridge-AB04-Guide.html` |
| `make production` | Python 3 | `outputs/AB04-production.zip` |

The HTML previews use simulated data. To refresh the README chart, run `node tools/chart.cjs`. It reads 24 samples from the MiniApp demo and plots the last 12. After changing the firmware display, regenerate the tutorial frames with `node tuya/tools/screens.cjs --write` and check them with `make dispatch`.

## Language support

Use English as the source text in [the typed catalog](../tuya/panel/src/i18n.ts) and add the Simplified Chinese translation alongside it. The panel reads the host app language on launch and foreground entry. When unavailable it falls back to the system language, then English. The offline demo exposes a language switch for testing. Language changes need no new DP, firmware or device storage.

## Host tests

Use macOS or Linux with Make, Git, a C compiler, Python 3, FFmpeg, Node.js 22 and npm.

```sh
make deps
make test
```

- `make deps` installs the locked panel packages and fetches pinned TuyaOpen Core sources under `.work/tuya`.
- `make audio` runs the C transport against loopback receivers. Allow local sockets. It needs neither Tuya nor a speaker.
- `make panel` runs TypeScript checks, component tests and the Ray production build.
- `make dispatch` checks Bluetooth state, buffering, history, DP round trips and OLED frames.

These tests cannot establish acoustic sync or verify phone behavior over the live cloud. Test those on the [prototype](setup.md#choose-speakers-and-play-audio).

## Firmware packages

Use a separate shell for each ESP-IDF version. The [setup guide](setup.md) covers tooling, partition layouts and provisioning.

| Active environment | Build only | Package under `outputs/` |
|---|---|---|
| ESP-IDF 6.0.1 | `make standalone` | `make direct-package` → `AirBridge-Direct-ESP32.zip` and `AirBridge-Source.zip` |
| ESP-IDF 5.4 after `make deps` | `make tuya` | `make package` → `AirBridge-Tuya-<panel version>.zip` |

The Tuya archive uses the **MiniApp** version in its filename. Firmware 0.4.0 pairs with panel 0.4.3. Run `python -m unittest tuya.tests.test_provision` after the firmware build in the provisioning environment described in [setup](setup.md#flash-the-board-and-provision-its-license). It uses simulated flash.

Keep IDE identifiers local. The tracked project template has empty `appid` and `projectId`. Never commit UUIDs, AuthKeys, serial logs or flash dumps. The production folder holds the selected print, PCB and assembly files so a builder can order a prototype without a CAD toolchain. Build directories, demo bundles, downloaded SDKs and local archives stay outside Git.
