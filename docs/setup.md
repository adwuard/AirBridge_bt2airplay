# AirBridge setup

[Project overview](../README.md) · [Hardware and wiring](hardware.md) · [Audio tests](audio.md) · [中文首页](../README.zh-CN.md)

AirBridge receives audio over Bluetooth Classic and sends it over Wi-Fi to one or two AirPlay speakers. The ESP32 handles the audio. You can disconnect the computer after setup and power the board over USB.

| Choose one firmware | Controls | Toolchain | First boot |
| --- | --- | --- | --- |
| [Standalone](#standalone) | Local web page | ESP-IDF 6.0.1 | Join the board's Wi-Fi hotspot |
| [Tuya](#tuya) | Tuya Smart and a panel MiniApp | ESP-IDF 5.4 | Provision a device license over USB, then add it over BLE |

Start with Standalone if you only need local playback. Tuya adds phone management, automatic reconnection and playback controls. The Standalone web UI uses Chinese labels. MiniApp 0.4.3 follows the Tuya app language and defaults to English. Chinese labels are included below for reference.

**Already paired?** Go straight to [Choose speakers and play audio](#choose-speakers-and-play-audio). The flash instructions here are for a new board. Changing firmware variants replaces the partition table. Preserve your existing configuration and check the [Standalone](../standalone/partitions.csv) and [Tuya](../tuya/firmware/partitions.csv) layouts before any migration. Never erase the whole chip to troubleshoot a connection.

## Before you power up

- Use an original ESP32 with Bluetooth Classic and PSRAM. The AB-04 design uses a Waveshare ESP32-DEV-KIT-WROVER-IE with 16 MB flash and 8 MB PSRAM. Both builds use the first 4 MB of flash.
- Connect the external 2.4 GHz antenna to the WROVER-IE before applying power. An OLED and external buttons are optional. See the [hardware guide](hardware.md) for assembly.
- Use a trusted 2.4 GHz Wi-Fi network with a WPA2-compatible access point. Keep the ESP32 and speakers on the same LAN. Allow multicast DNS and direct traffic between devices. Avoid guest networks with client isolation.
- Lower the speaker volume before the first test. Starting with firmware 0.3.1, live Bluetooth audio passes through at 0 dB. The signal is about 12 dB higher than on 0.3.0 at the same source level. The built-in channel test remains attenuated.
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

The **0.4.3** MiniApp includes a seven-part illustrated guide for **0.4.0** firmware. Open the book icon and select **Read audio quality** (读懂音频质量) for the three OLED examples. Use **View audio quality** (查看音频质量) to switch to the device readings. The **Audio quality** (音频质量) page reads the optional `q` and `x` fields in DP 103. Summaries arrive every five minutes during playback, at the end of a session or on manual refresh. Older firmware can omit these fields.

Under **Trends** (趋势), tap a bar for the sample time and value. Orange and red guides mark low buffer levels (below 600 and 300 ms) and weak Wi-Fi signals (at or below −75 and −85 dBm). These are diagnostic guides. A red bar in **丢包** means the cumulative count of failed original sends rose since the previous sample. The bitrate line shows the mean of saved samples, which varies with the audio content.

Keep the existing 14 data points. The [DP reference](../tuya/PROTOCOL.md) lists the field order.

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
4. Disconnect any previous phone. Tap **Open pairing** (开放配对 or 开启配对) in the browser or MiniApp. You can also use the controls below. Select **AirBridge** in the phone's Bluetooth settings within 120 seconds. Select it as the media output and start playback at low volume.

## Buttons and troubleshooting

**Check the firmware version first.** The following steps apply to 0.3.x and 0.4.0 firmware. On Tuya 0.2.x, tap to pair and double-tap BOOT to test. There is no OLED menu. Holding the button for five seconds and releasing it in audio mode can unbind the device.

After startup, use **BOOT / IO0** or the **red button / GPIO26**. Both work the same way. **EN / RESET** is a dedicated hardware reset. It interrupts playback and keeps settings. Leave it alone during normal use.

| Action in audio mode | With an OLED | Without an OLED |
| --- | --- | --- |
| Tap once | Next page or next list item | Open pairing if no phone is connected |
| Double-tap after pausing the phone | On an overview page, Standalone plays a six-second tone. Tuya plays alternating left and right voice cues. | Same test |
| Hold for at least 0.8 seconds and release before 2.4 seconds | Enter or confirm | Confirm a pending Wi-Fi reset only |
| Hold for at least 2.4 seconds and release | Go back without running the selected action | At eight seconds, release to start the two-step Wi-Fi reset below |

**Stereo startup.** Allow 1–2 seconds of extra silence at the beginning of a dual Bluetooth session. On the QoS page, hold for a second and release. `TX L/R` is the largest gap between local sends for matching left and right packets. Only a listening test or an acoustic measurement can check speaker output.

**OLED navigation.** Tap through **AIRBRIDGE** (playback), **QOS**, **WI-FI**, **DEVICES** and **MENU**. The Wi-Fi page shows the device IP. Tuya keeps this address off the panel. On any of the first four pages, hold for about one second and release to open details. The Wi-Fi details show the firmware version on Tuya and **Direct** on Standalone. A progress bar fills from left to right while you hold the button. Enter the menu to choose Pair phone (蓝牙配对), Test (音箱试听), Restart (重启设备), Set up Wi-Fi again (重新配网) or Back (返回). Restart and Wi-Fi setup both open a second prompt with Cancel selected. Tap to select **确定** (Confirm), then hold for about one second and release. The prompt times out after 12 seconds.

**If the screen goes blank.** Firmware 0.3.2 automatically retries OLED detection after a failed startup check or a failed screen update. When the screen reconnects, the firmware cancels pending button actions and confirmations. Release the button and start again once you see the display.

**Changing networks.** Confirming **重新配网** on Tuya requests account unbinding and clears Wi-Fi settings. Add the device again afterward. The license, Bluetooth records and speaker choices remain. On Standalone the board reopens its setup hotspot. Keep backups private and avoid distributing full flash dumps.

- **Without an OLED**, hold for eight seconds and release. While the LED alternates red and orange, press again and release after at least 0.8 seconds but before 2.4 seconds. Complete this second press within five seconds. A timeout or any other action cancels the request. A single long press cannot unbind a device running 0.3.x.
- **During Tuya onboarding**, the long Back gesture only restarts setup. It does not trigger another unbind.

| RGB LED | Meaning |
| --- | --- |
| Slow orange blink / slow purple blink | Wi-Fi setup / reconnecting to Wi-Fi |
| White pulse / fast blue blink | Idle / open for phone pairing |
| Steady green / fast cyan blink | Phone connected / sending audio |
| Double red blink | A recent original audio packet failed to send after retries |
| Double amber blink | The Bluetooth input buffer recently ran empty |
| Alternating red and orange | Waiting for Wi-Fi reset confirmation |

**Packet delay.** From QoS, hold for about a second and release twice to open the [send delay histogram](audio.md#packet-delay-distribution). The bar labels indicate the lower edge of each bin in milliseconds.

**Checking playback.** Look at the OLED QOS page or **Audio quality** in the local MiniApp. Open **展开传输统计** (Show transport statistics) for packet counts and the longest send delay. Rising input underruns point to the Bluetooth side. Try moving the phone closer. Frequent retransmission requests point to the speaker link. Compare one speaker with two and check the Wi-Fi signal.

- **No AB04 in nearby devices** — Once activated, the board stops advertising for setup. Refresh the device list in the original Tuya account and home. Look for AirBridge.
- **Activated but offline** — Check Wi-Fi and internet access. In the Tuya device logs, look for an online event and DP 103 after activation. See [Tuya diagnostics](../tuya/README.md) if MQTT stays offline.
- **No speakers or no sound** — Check LAN isolation and receiver access settings, then run the channel test. If the prompts play, check the phone's Bluetooth media output. For dropouts, try one speaker with the board closer to the access point.
