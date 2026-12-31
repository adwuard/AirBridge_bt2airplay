# AirBridge setup

[Project overview](../README.md) · [Hardware and wiring](hardware.md) · [Audio tests](audio.md) · [中文首页](../README.zh-CN.md)

AirBridge receives audio over Bluetooth Classic and sends it over Wi-Fi to one or two AirPlay speakers. The ESP32 handles the audio. You can disconnect the computer after setup and power the board over USB.

| Choose one firmware | Controls | Toolchain | First boot |
| --- | --- | --- | --- |
| [Standalone](#standalone) | Local web page | ESP-IDF 6.0.1 | Join the board's Wi-Fi hotspot |
| [Tuya](#tuya) | Tuya Smart and a panel MiniApp | ESP-IDF 5.4 | Provision a device license over USB, then add it over BLE |

Start with Standalone if you only need local playback. Tuya adds phone management, automatic reconnection and playback controls. The current interfaces use Chinese labels, shown alongside the English instructions below.

**Already paired?** Go straight to [Choose speakers and play audio](#choose-speakers-and-play-audio). The flash instructions here are for a new board. Changing firmware variants replaces the partition table. Preserve your existing configuration and check the [Standalone](../standalone/partitions.csv) and [Tuya](../tuya/firmware/partitions.csv) layouts before any migration. Never erase the whole chip to troubleshoot a connection.

## Before you power up

- Use an original ESP32 with Bluetooth Classic and PSRAM. The AB-04 design uses a Waveshare ESP32-DEV-KIT-WROVER-IE with 16 MB flash and 8 MB PSRAM. Both builds use the first 4 MB of flash.
- Connect the external 2.4 GHz antenna to the WROVER-IE before applying power. An OLED and external buttons are optional. See the [hardware guide](hardware.md) for assembly.
- Use a trusted 2.4 GHz Wi-Fi network with a WPA2-compatible access point. Keep the ESP32 and speakers on the same LAN. Allow multicast DNS and direct traffic between devices. Avoid guest networks with client isolation.
- Use receivers that allow classic AirPlay (RAOP) over UDP. AirBridge cannot enter a speaker PIN or password. Keep the speakers at low volume for testing.

### Get the source

The commands below assume macOS or Linux. If you already have a checkout, start in its root directory. Otherwise, clone the repository with a GitHub account that has access.

```sh
git clone https://github.com/adwuard/AirBridge_bt2airplay.git
cd AirBridge_bt2airplay
```

Use a USB data cable and release **BOOT** when powering up. Activate the ESP-IDF environment for your chosen build. The first build downloads dependencies.

```sh
idf.py --version
python -m serial.tools.list_ports -v
PORT=/dev/cu.EXAMPLE
```

Replace the example port with your board's USB serial port. On Linux it may look like `/dev/ttyUSB0`. Close any serial monitor before flashing.

## Standalone

With ESP-IDF 6.0.1 active, build and flash the [local firmware](../standalone/README.md).

```sh
(
  cd standalone &&
  idf.py set-target esp32 &&
  idf.py build &&
  idf.py -p "$PORT" -b 230400 flash monitor
)
```

1. Read the OLED or the 115200 baud serial output. If needed, tap **EN** once. Record the hotspot name `airbridge-xxxx`, the 16-character `Setup key` and the four-character `Web code` privately. Press **Ctrl+]** to close the monitor.
2. Join `airbridge-xxxx` with the **Setup key**. Stay connected even if your phone reports no internet access. Open `http://192.168.4.1`.
3. Enter the **Web code** in the four boxes. Letters are case-insensitive. The page submits automatically. Type your 2.4 GHz Wi-Fi network name (SSID) and password, then tap **Save and restart** (保存并重启).
4. Return your phone to the home network. Open `http://airbridge-xxxx.local` using the same suffix, or use the board's IPv4 address from the router or serial output. Sign in with the same **Web code**.
5. Continue to [speaker selection](#choose-speakers-and-play-audio). Keep the HTTP management page private to your LAN.

## Tuya

### Prepare the product and panel

Create or select a Wi-Fi and BLE product that supports your TuyaOpen device licenses. Obtain a unique UUID and AuthKey for each board. The repository ships without device credentials. Tuya handles setup and control. Audio stays on your LAN, while phone and speaker names, settings and diagnostics can sync through Tuya.

Configure the 14 data points (DPs) in [dps.json](../tuya/dps.json). Use string data points carrying JSON, up to 255 UTF-8 bytes each. Match the IDs, identifiers and directions exactly.

| DP | Direction | Contents |
| --- | --- | --- |
| 101 | Panel to device | Command |
| 102–103 | Device to panel | Command acknowledgment and current state |
| 104–107 | Device to panel | Paired phones, up to eight |
| 108–113 | Device to panel | Discovered speakers, up to twelve |
| 114 | Device to panel | Saved speaker names |

To build the [panel MiniApp](../tuya/panel/README.md), use Node.js 22 and npm.

```sh
(cd tuya/panel && npm ci --legacy-peer-deps --ignore-scripts && npm run check)
```

Import `tuya/panel/` into Tuya MiniApp IDE and select your panel project and product. Use `dist/tuya` as the build directory. Make the panel available to your test account and select it under **Device Interaction** for that product. The offline preview uses simulated data.

### Flash the board and provision its license

Activate ESP-IDF 5.4 and keep the `standalone/` and `tuya/` directories side by side. The firmware shares the audio engine between them. Use Git to fetch the pinned TuyaOpen Core dependencies through the bootstrap script.

```sh
sh tuya/tools/bootstrap.sh
bash tuya/tools/build.sh
(cd tuya/firmware && idf.py -p "$PORT" -b 230400 flash)
```

An unlicensed board waits for credentials. Close the serial monitor and use a separate Python environment for [USB provisioning](../tuya/tools/provision.py). This tool targets development boards with Secure Boot and flash encryption disabled. Anyone with physical access may be able to read the credentials.

```sh
python3 -m venv .work/provision
PY=.work/provision/bin/python
"$PY" -m pip install esptool==5.7.0 esp-idf-nvs-partition-gen==0.1.9 pyserial==3.5
"$PY" tuya/tests/test_provision.py
"$PY" -m esptool --chip esp32 --port "$PORT" read-mac
```

Verify the board's base MAC, remove the separators and replace the example below with the 12 hexadecimal digits. Run this once for a new board.

```sh
"$PY" tuya/tools/provision.py --port "$PORT" --mac 001122334455 --check-setup
```

Enter the product PID (16 characters), UUID (16 or 20) and AuthKey (32) at the hidden prompts. Keep these case-sensitive values out of shell arguments, screenshots and commits. The tool checks the board and firmware, writes only the `ab_keys` partition, verifies it and restarts the board. If it detects a different license or existing cloud data, stop and check the device's ownership.

### Add the device in Tuya Smart

1. Wait for `AirBridge: BLE advertising started` and `Tuya BLE netcfg ready`. Let the USB check finish before starting setup.
2. Connect your phone to 2.4 GHz Wi-Fi, enable Bluetooth and allow nearby device discovery. In Tuya Smart, select the intended home, tap **Add Device** and look for **AB04**.
3. Follow the Wi-Fi prompts. After activation the board restarts in audio mode. Open the device from the home screen. The Tuya build disables the local hotspot and web page.

## Choose speakers and play audio

1. Pause playback. In the local web page, choose **Scan LAN** (扫描局域网). In the Tuya panel, tap the left or right speaker icon. Choose **Single** (单音箱) for one stereo receiver or **Dual** (双音箱) for two distinct receivers.
2. Select the speaker or assign left and right. Tap **Save** (保存目标 or 保存音箱). Dual mode uses two independent RAOP sessions. Speaker buffering can cause a timing difference.
3. Lower the speaker volume and run **Channel test** (左右声道测试 or 声道测试). The six-second voice prompts alternate left and right twice. Use **Swap** (互换左右) if reversed.
4. Disconnect any previous phone. Tap **BOOT / IO0** once, then select **AirBridge** in your phone's system Bluetooth settings within 120 seconds. Select it as the media output and start playback at low volume.

## Buttons and troubleshooting

| Action after boot | Standalone | Tuya |
| --- | --- | --- |
| Tap BOOT in audio mode | Open Bluetooth pairing | Open Bluetooth pairing |
| Double-tap BOOT while idle | Six-second test tone | Left and right voice prompts |
| Hold BOOT for five seconds and release in audio mode | Reopen Wi-Fi setup | Request account unbinding and reset Wi-Fi |
| Tap EN or RESET | Restart and keep settings | Restart and keep settings |

The red button on the optional HMI-04D supports the short and long press actions. Use the onboard **BOOT** button for double-taps.

**Use EN for a normal restart.** A long press on Tuya can remove the existing binding. It preserves the license, Bluetooth records and speaker choices. Keep backups private and avoid distributing full flash dumps.

- **No AB04 in nearby devices** — Once activated, the board stops advertising for setup. Refresh the device list in the original Tuya account and home. Look for AirBridge.
- **Activated but offline** — Check Wi-Fi and internet access. In the Tuya device logs, look for an online event and DP 103 after activation. See [Tuya diagnostics](../tuya/README.md) if MQTT stays offline.
- **No speakers or no sound** — Check LAN isolation and receiver access settings, then run the channel test. If the prompts play, check the phone's Bluetooth media output. For dropouts, try one speaker with the board closer to the access point.
