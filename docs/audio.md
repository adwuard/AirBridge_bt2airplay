# AirBridge audio measurements

[Project overview](../README.md) · [Setup and playback](setup.md#choose-speakers-and-play-audio) · [中文首页](../README.zh-CN.md)

These tests used an unenclosed ESP32 running the **Standalone** firmware. The first test followed phone audio through the bridge. The second used a recording stored on the ESP32 to check which speaker played each channel. The figures retain their original Chinese labels. The tables and captions below give the results in English.

## One HomePod over Wi-Fi

A phone sent 44.1 kHz stereo audio over Bluetooth Classic. The board decoded it, queued PCM samples and sent them to the same HomePod in both runs.

| Sender measurement | Initial run | After tuning |
|---|---:|---:|
| Audio duration, calculated from packet counts | 63.2 s | 93.3 s |
| Packets accepted by the local network stack | 3,489 | 11,692 |
| Packets still unsent after retries | 4,427 | 0 |
| Retransmission requests from the speaker | 2,400 | 0 |
| Bluetooth queue underruns | 0 | 0 |
| Maximum time behind the send schedule | 84 ms | 18 ms |
| Mean Wi-Fi signal strength | −73.8 dBm | −48.4 dBm |

The Bluetooth queue never ran dry, even during the first run. The sender was struggling to get packets out over Wi-Fi. The second run used different access point selection, channel width, radio rates and transmit queue priorities. The signal was also much stronger. These runs cannot isolate the effect of any one change.

The queue held **1,160–1,237 ms** of decoded audio across 93 samples in the second run. The target is 1,200 ms. The 18 ms figure measures how late the ESP32 sent a packet relative to its schedule. The speaker's playback time is unknown.

<details>
<summary>View the two runs and the 93 queue samples</summary>

![Sender counters for both runs, followed by the Bluetooth queue trace around the 1.2 second target](images/buffer.png)

</details>

### How long until the music starts?

Bluetooth buffering and AirPlay session setup overlap. In one startup trace the queue already held 2,020 ms of audio before the first packet went out. By the time the board had sent 35 packets it held 1,233 ms. Simply adding buffering time and connection time would count part of that interval twice.

The speaker also buffers audio. End-to-end latency remains unmeasured. A useful follow-up is to film a tap on Play and record the speaker on the same timeline, comparing a cold start with resuming an existing session.

## Two HomePods with independent left and right channels

Sending a stereo stream to the group leader alone played **both prompts from one speaker** in our setup. Dual mode requires two separately reachable classic AirPlay receivers. Select both targets in AirBridge and save the assignment.

The [sender](../standalone/main/raop.c) opens two RAOP sessions. For every 352 stereo frames it copies the left samples into both channels of one stream and the right samples into both channels of the other. Each packet pair shares a timestamp. At 44,100 frames per second a pair represents about **7.98 ms** of audio. The two speakers manage their own buffers and playback clocks.

<details>
<summary>See how timestamps line up across the two streams</summary>

![Two speaker streams start together and advance by 352 frames for each matching pair of timestamps](images/timing.png)

</details>

| Six-second channel test | Result |
|---|---|
| Input | Built-in Chinese voice prompts, bypassing the phone and Bluetooth |
| Packets sent | 752 per speaker, 1,504 total |
| Final send failures | 0 |
| Listener report | Left, right, left, right from the intended physical speakers |

![Source waveforms for the four alternating spoken cues during the six-second channel test](images/channels.png)

These waveforms show the **source recording**. The listening test confirmed channel assignment. Measuring the acoustic offset would require recording both speakers together. Swapping L and R changes the assignment only. Native AirPlay 2 group synchronization and long-duration dual-speaker operation with Tuya cloud traffic remain outside these results.

## Diagnose a dropout

1. Pause the phone, lower the speaker volume and run **Channel test** (左右声道测试 or 声道测试). If it breaks up, check Wi-Fi signal and receiver access first.
2. If the prompts play cleanly, start phone playback. Confirm that the phone routes media to AirBridge. On Standalone, compare Bluetooth queue underruns with final send failures and retransmission requests.
3. Test one speaker near the access point, then add the second. Two streams roughly double Wi-Fi audio traffic. For a useful comparison, change one variable at a time and record signal strength and playback duration.

See the [loopback tests](../standalone/tests/test_direct.py) for channel routing, matching timestamps and per-speaker retransmissions. The [Standalone troubleshooting guide](../standalone/README.md#有声音但断续或有杂音) describes the counters on the local web page.
