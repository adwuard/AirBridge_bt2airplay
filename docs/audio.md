# AirBridge audio measurements

[Project overview](../README.md) · [Setup and playback](setup.md#choose-speakers-and-play-audio) · [中文首页](../README.zh-CN.md)

The original **Standalone** tests measured a single receiver and checked the left and right channels by ear. The [Tuya tests](#tuya-bluetooth-and-dual-output) follow a phone stream through the same audio path with the cloud connection active. All runs used a development board outside its enclosure.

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

## Tuya Bluetooth and dual output

On ESP-IDF 5.4, a phone negotiated SBC configuration `0x21` (44.1 kHz joint stereo). Firmware 0.2.0 counted the two samples in each stereo frame as consecutive mono frames. This doubled the apparent duration and caused repeated buffer trims. Starting with 0.2.1 the [SBC parser](../standalone/main/sbc_format.h) preserves both channels. The board received about 44,100 frames per second during continuous playback.

### Signal strength and local send failures

The board targeted two HomePods with separate L16 streams in the 0.2.1 setup. The two streams together require 2.82 Mbit/s of audio payload. The following windows had different signal levels and traffic conditions. They illustrate congestion in one room. Other networks may behave differently at the same RSSI.

| Window | Mean RSSI | Accepted locally | Unsent after retries |
|---|---:|---:|---:|
| First session, 15 s of audio | −78.4 dBm | 386 | 3,376 |
| After a restart, 54.2 s | −49.7 dBm | 11,343 | 2,248 |
| Later in the same session, 164.7 s | −45.1 dBm | 41,262 | 16 |

The first session had no Bluetooth buffer underruns. Even with the best signal, the final window included one underrun. Transport failures followed by failed speaker discovery could leave the board idle until the phone restarted playback.

### Firmware 0.2.2

The restored station tries the strongest compatible access point before starting Bluetooth. A failed connection returns to normal network selection. During live playback the sender retries transient failures with increasing delays of up to 30 seconds. Each retry rediscovers the saved speakers. Stopping playback cancels pending retries.

When both speakers advertise Apple Lossless, the [encoder](../standalone/main/pair_alac.h) sends the assigned signal once with a silent difference channel. Each receiver decodes two identical channels. The encoder preserves the samples it receives after resampling and any preview gain changes. Single speakers and other pairs keep L16. Each receiver has its own packet history for retransmission.

For the frame format, see Apple's [channel pair decoder](https://github.com/macosforge/alac/blob/master/codec/ALACDecoder.cpp) and [residual decoder](https://github.com/macosforge/alac/blob/master/codec/ag_dec.c), along with the [FFmpeg ALAC implementation](https://github.com/FFmpeg/FFmpeg/blob/master/libavcodec/alac.c).

The [loopback test](../standalone/tests/test_direct.py) sends 261 packets per speaker, requests retransmissions before and after the history wraps and checks the decoded PCM against the expected output. Install FFmpeg to run this test. A separate host check decoded 114,048 synthetic frames with FFmpeg and macOS Core Audio. Both returned identical samples.

### Dual ALAC with Tuya online

The phone sent 44.1 kHz stereo SBC. Both HomePods accepted ALAC. Each column covers one playback window. Music, duration and Wi-Fi contention varied between runs.

| Sender measurement | 0.2.2 | 0.3.0 with OLED |
|---|---:|---:|
| Audio duration from both packet counters | 54.4 s | 286.4 s |
| Original packets accepted locally | 13,638 | 71,622 |
| Originals unsent after retries | 0 | 130 (0.18%) |
| Requested packets / accepted retransmissions | 0 / 0 | 346 / 177 |
| Bluetooth queue underruns | 1 | 0 |
| Combined accepted audio payload | 797 kbit/s | 867 kbit/s |
| Peak send lateness | 51 ms | 86 ms |

The listener reported uninterrupted playback during the 0.3.0 test. The OLED menu was in use while audio was streaming. After one startup trim during speaker setup, the Bluetooth queue held 1,153–1,277 ms across the sampled playback interval before the phone paused. Starting playback partway through the queued audio can skip the opening notes. A trim, a Bluetooth underrun and an unsent RTP packet are three separate events.

Each pair of packets covers 352 frames. The rate above divides the accepted payload bits by the audio duration, excluding headers and retransmissions. A receiver can request the same packet more than once. The sender coalesces duplicates and expires stale requests. Subtracting retransmissions from requests cannot tell us how many samples went unheard.

### Live and preview levels since 0.3.1

Bluetooth playback now uses unity gain at the RTP packetizer. A sample of 32,767 remains 32,767 and −32,768 remains −32,768. This removes the previous factor of ¼ and two-second starting fade for live audio. It does not change the phone or speaker volume, normalize quiet material or reverse losses from Bluetooth encoding. Lower both speaker volumes before testing. Built-in tests retain the original ¼ amplitude and two-second fade. The measurements above predate this change.

Loopback tests compare full-range PCM for single and paired L16 and independently decode paired ALAC. One special case is a +32,768 difference following a zero run. To avoid a decoder-dependent history update, the encoder sends that packet with direct residuals. The corresponding history rules are in [Apple’s decoder](https://github.com/macosforge/alac/blob/master/codec/ag_dec.c) and [FFmpeg’s decoder](https://github.com/FFmpeg/FFmpeg/blob/master/libavcodec/alac.c). An independent check of 1,459 packets (513,568 stereo frames) decoded with FFmpeg and macOS Core Audio matched the input samples byte for byte.

### Reproducing brief stalls

- **Bluetooth input.** The [buffer test](../standalone/tests/buffer_test.c) models a three-second input dip seen on 0.2.2. Since 0.3.0, an underrun can raise the 1,200 ms refill target by 400 ms, up to 2,000 ms. At 44.1 and 48 kHz a second simulated dip was absorbed at 1,600 ms. A quick refill can restart earlier. A fresh session starts at 1,200 ms.
- **Wi-Fi output.** The dual-output retry deadline is 116 ms past the scheduled send time, up from 64 ms. Version 0.3.1 added a wait to every short packet interval. The prototype repeatedly exceeded its 150 ms lateness limit even without a busy socket. Version 0.3.2 applies the 2 ms minimum spacing only to the next 12 pairs after a busy send. Encoding time counts toward the interval. The single-speaker deadline remains 64 ms. The [loopback test](../standalone/tests/test_direct.py) blocks both audio sockets for 85 ms across a sync update. Each receiver gets 156 packets in sequence with matching RTP clocks and no duplicates.

### Firmware 0.3.2 on the prototype

After the application-only update, the board detected the 128×64 display, rejoined Wi-Fi and connected to Tuya. The phone negotiated 44.1 kHz stereo SBC. The sender selected two ALAC receivers and logged 0 dB live gain.

The first **45.2 seconds** contained 11,328 original packets and 5,810,733 accepted payload bytes, about **1.03 Mbit/s combined**. The Wi-Fi stack reported 22 temporary busy events. All original packets were accepted locally, with no speaker retransmission requests or Bluetooth underruns. Peak send lateness was 57 ms and mean signal strength was −37.4 dBm. This window ends before the phone continued sending silent samples.

There was one startup trim as the board caught up with audio accumulated during discovery and session setup. Subsequent queue readings were 1,140–1,221 ms. These counters describe one short run at a strong signal. They cannot establish acoustic continuity, stereo alignment or performance in other rooms.

## Packet delay distribution

Firmware 0.4.0 times every successful original audio packet from its scheduled send time to local socket acceptance. The two streams share one histogram. It includes stereo warm-up. A temporary busy return adds time to the eventual successful send, without adding a separate sample. Failed originals and requested retransmissions have separate counters. The six bins start at **0, 2, 4, 8, 16 and 32 ms**. The last includes everything at or above 32 ms.

On the OLED, go to **QoS**, hold for about a second and release to see session counters. Repeat to see **TX DELAY MS**. The 95th percentile is shown as a bin boundary. For example, a P95 in the 2–4 ms bin means at least 95% of successful sends were less than 4 ms late. A large tail above 8 ms can indicate local congestion. These values do not measure receiver playout or left–right acoustic timing.

The panel uses cumulative packet shares rounded to 1/65535. Very rare delays can round to zero. The ESP32 keeps exact counts for the current session. The panel receives summaries every five minutes during playback, on stop and on demand. A 24-hour simulation of uninterrupted playback produced 288 scheduled updates. Control traffic, session transitions and reconnects use additional requests.

Use **音频质量 → 历史 → 同步设备记录** to recover the last 12 finished Bluetooth sessions held in RAM since boot. The panel caches 30 sessions per device on the phone, with up to 60 observed trend points per session. Backfilled summaries do not supply missing trend points or wall-clock timestamps.

## Stereo startup in 0.3.3

A listener reported that the speakers could sound out of sync for several seconds after startup. The earlier tests established channel assignment and packet throughput. They did not measure speaker timing.

1. **Prepare both receivers.** ANNOUNCE and SETUP for the two receivers share an event loop. The sender queues both RECORD requests with the same first sequence and RTP timestamp. It waits for both successful replies. A rejection closes both sessions before audio starts.
2. **Warm the playback clocks.** The sender uses one monotonic clock for timing replies and both RTP streams. It sends the same initial time mapping to both receivers, then 126 pairs of silent packets (1.006 s). With no successful timing reply on either leg or a failed original send, it extends the warm-up to 252 pairs (2.011 s). The board does not consume phone PCM during this interval. It allows the additional queued samples to remain after startup, so pausing can leave a longer tail. The existing limit on older discovery backlog still applies. Single speakers and built-in tests skip the extra warm-up.
3. **Keep the clocks together.** Every 126 packets, both speakers get the exact same 20-byte RTP/NTP mapping. An unavailable socket retries only its missing copy with the original timestamps. The sender waits up to 96 ms for each startup mapping, then reconnects the pair if necessary. A failed first marker also ends the pair. During music, retries run alongside normal sends. Three consecutive incomplete synchronization rounds trigger joint recovery.
4. **Measure the right interval.** OLED QoS detail shows `TX L/R`, the maximum elapsed time between local acceptance of two original packets with the same sequence number. The UART counts unmatched originals separately. The reported Audio-Latency fields are diagnostic. They cannot establish acoustic delay, so the firmware makes no fixed adjustment to either channel. See [OwnTone’s handling of the RECORD reply](https://github.com/owntone/owntone-server/blob/master/src/outputs/raop.c#L3236-L3243) and [Shairport Sync’s receiver latency calculation](https://github.com/mikebrady/shairport-sync/blob/master/rtp.c#L384-L438).

The [loopback suite](../standalone/tests/test_direct.py) delays one RECORD response by 80 ms, injects a one-sided 16 ms send stall and rejects one copy of both the initial and periodic sync. It checks identical anchors, uninterrupted packet numbering and the first full-level samples after warm-up. A separate test omits timing requests on one side.

**Prototype check.** With two HomePods, Bluetooth at 44.1 kHz, ALAC output and Tuya online, the listener heard both channels together from the first sound. During the silent first 126 packet pairs, the ESP32 answered three timing requests per speaker. At 7,972 pairs (63.6 s including warm-up), all 64 synchronization rounds had been accepted locally. There were seven temporary busy events, zero unmatched originals, zero final send failures and zero input underruns. The maximum local send interval within a pair was 39.994 ms. Of those pairs, 43 exceeded one packet period. The serial monitor samples RTP and pair counters in separate lines, so the two snapshots may differ by a few packets.

The board trimmed the accumulated Bluetooth queue once at startup. The live queue then held about 2.2 seconds of samples, including the warm-up allowance. The opening of a track can still be shortened while finding and connecting to the speakers. The listener report covers one startup, without a calibrated acoustic measurement.

For a listening check, start a fresh Bluetooth session with a centered voice or isolated percussion and sit equidistant from the speakers. Listen for a split attack in the first 15 seconds and compare with the following 15 seconds. Measuring the offset in milliseconds requires a synchronized recording of both outputs. The board cannot read the HomePods’ acoustic playback positions.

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
2. If the prompts play cleanly, start phone playback. Confirm that the phone routes media to AirBridge. Open **QoS** on the OLED. A double amber flash means a Bluetooth underrun. A double red flash means an original audio packet exceeded the local retry budget. Either warning lasts five seconds after the latest event.
3. Test one speaker near the access point, then add the second. Check the actual output codec and combined bitrate each time. Two L16 streams double the payload of one L16 stream, while two ALAC streams can use less. Record signal strength and playback duration.

See the [loopback tests](../standalone/tests/test_direct.py) for channel routing, matching timestamps and per-speaker retransmissions. The [Standalone troubleshooting guide](../standalone/README.md#有声音但断续或有杂音) describes the counters on the local web page.
