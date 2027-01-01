import { t } from './i18n';
export const getGuide = (): { title: string; lead: string; steps: string[]; note: string }[] => [
  {
    title: t("Meet AirBridge"),
    lead: t("Your phone plays over Bluetooth. AirBridge sends the audio to AirPlay speakers over Wi-Fi."),
    steps: [
      t("With the screen up, attach the 2.4 GHz antenna on the right before connecting USB-C power on the left."),
      t("The red button beside the screen works like BOOT (IO0). Tap to change pages or, without a screen, start pairing."),
      t("The small white RESET button above and left of the red button interrupts playback immediately. Release to restart with settings intact."),
    ],
    note: t("For firmware 0.4.x. On 0.2.x, tap to pair. Holding for five seconds can unlink the device. To switch phones, just disconnect the current one."),
  },
  {
    title: t("Wi-Fi setup"),
    lead: t("Add AirBridge in Tuya Smart before pairing for Bluetooth audio."),
    steps: [
      t("Enable Bluetooth and join the 2.4 GHz Wi-Fi network used by your speakers."),
      t("When orange flashes slowly, stand near AirBridge. Tap Add Device in Tuya Smart, select AB04 and enter your Wi-Fi password."),
      t("Wait for activation and restart. Open AirBridge in the same account and home. Choose speakers once it is online."),
      t("Pause before changing networks. Resetting Wi-Fi requests an unlink and clears the network. You will need to add the device again."),
      t("With a display, tap to reach Menu. Hold for a second and release to enter. Select Wi-Fi reset the same way. Tap to change Cancel to Confirm, then hold for a second and release."),
      t("Without a display, hold for eight seconds and release. While red and orange alternate, confirm within five seconds by holding for 0.8 to under 2.4 seconds and releasing. Other actions or a timeout cancel."),
    ],
    note: t("“No license” requires provisioning. Wi-Fi reset keeps phone and speaker records. Check the original account after an offline reset. During setup a long back press restarts setup."),
  },
  {
    title: t("Pair your phone"),
    lead: t("AirBridge remembers eight phones and plays from one at a time."),
    steps: [
      t("Tap the Bluetooth icon. Disconnect the current phone and tap Pair phone. You can also pair from the device menu or tap the red button on a board without a display."),
      t("Within 120 seconds, select AirBridge in Bluetooth settings and choose it for media output."),
      t("Set your usual phone as preferred. Auto-reconnect tries the list in order for up to two rounds after startup or an unexpected disconnect."),
      t("Lower speaker volume before playing. Try play, pause and skip. Since 0.3.1 the bridge passes through the original level, about 12 dB louder than before. Test cues remain quieter."),
    ],
    note: t("Skipping requires AVRCP support on your phone and player. A manual disconnect pauses reconnection. A forgotten phone must pair again."),
  },
  {
    title: t("Set up speakers"),
    lead: t("Face your speakers from your listening position. The one on your left is the left channel."),
    steps: [
      t("Pause and wait for the stream to stop. Tap a speaker icon to find receivers on your network."),
      t("Choose Single to send both channels to one speaker. For Dual, tap the left and right icons and choose a different speaker for each."),
      t("Tap Save speakers. Lower the volume and tap Test channels. The six-second test alternates left and right twice."),
      t("If the sides are reversed, tap the arrows between the speakers and test again. Resume playback on your phone."),
    ],
    note: t("Select both speakers even if paired in Apple Home. Dual playback starts with one to two seconds of silence for sync. Keep the volume low while waiting."),
  },
  {
    title: t("Display, buttons and LED"),
    lead: t("On 0.4.x use the red button or BOOT. Release BOOT during power-up. The LED sits in the second slot from the left."),
    steps: [
      t("Tap for Playback, QoS, Network, Device and Menu. In a list, tap for the next item. The IP appears only on the Network screen."),
      t("The bar fills from left to right. Release after 0.8 seconds but before 2.4 to enter or confirm. Release at 2.4 seconds or later to go back without selecting."),
      t("The menu offers pairing, speaker test, restart, Wi-Fi reset and back. Restart and Wi-Fi reset require confirmation and default to Cancel."),
      t("Pause and wait for the stream to end. Double-tap on an overview screen to test. Without a display, double-tap to test or tap once to pair. RESET is rarely needed."),
      t("Slow orange means setup, slow purple means Wi-Fi reconnection and soft white means idle. Fast blue means pairing, steady green means connected and fast cyan means streaming."),
      t("Two red flashes indicate a failed send. Two amber flashes indicate an input underrun. Alternating red and orange asks you to confirm Wi-Fi reset."),
    ],
    note: t("Firmware 0.2.x has no menus. Only BOOT supports double-tap testing. A five-second hold can unlink the device."),
  },
  {
    title: t("Read audio quality"),
    lead: t("Play over Bluetooth and open Audio quality. Tap the screen below to cycle through one dual-speaker session."),
    steps: [
      t("Tap to reach QoS. Hold for one second and release for stats. Repeat for send delay. Hold for 2.4 seconds and release to go back."),
      t("In Overview, tap a bar for its share of successful original packets. P95 in the 4–8 ms band means at least 95% were under 8 ms late."),
      t("Stats sync every five minutes and when streaming ends. Tap Refresh for an earlier update. Alerts cover the last interval. The histogram covers the session."),
      t("In Trends, tap bars for bitrate, buffer, signal or loss. The bitrate line marks the sample mean. Orange and red mark low buffer or weak signal. Red loss bars show new failures. Vertical dashes mark gaps over 310 seconds."),
      t("In History, Sync history retrieves two summaries per page. Summaries alone have no trend. Restart clears the 12 sessions on the device. The phone keeps up to 30."),
    ],
    note: t("Only successful original sends enter the histogram. Failures and resends are counted separately. L/R send timing cannot measure speaker playback sync. Channel tests create no Bluetooth history."),
  },
  {
    title: t("Troubleshooting"),
    lead: t("No sound? Pause playback, lower the speaker volume and run Test channels."),
    steps: [
      t("If the test works, choose AirBridge for media output, check the volume and resume."),
      t("If the test is silent, check that both devices share a network. Scan again and save one speaker first."),
      t("If only one side plays, choose Dual, assign different speakers to L and R and test both."),
      t("For stuttering, open Audio quality and expand stream stats. If underruns rise, move the phone closer. If failures or resends rise, check Wi-Fi and try one speaker."),
      t("Can’t find AB04? Refresh the original account and home. Activated devices stop advertising for setup. Switching phones does not require Wi-Fi setup."),
      t("If Audio quality is missing, check the MiniApp version. Flashing firmware alone does not update the panel."),
    ],
    note: t("The demo is silent. If a real device is offline, check power and Wi-Fi, then restart from the device menu if needed."),
  },
];
