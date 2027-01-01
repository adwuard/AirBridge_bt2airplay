import { t } from '../../i18n';
import React, { useEffect, useState } from 'react';
import { Image, Text, View, pageScrollTo } from '@ray-js/ray';
import { getGuide } from '../../guide';
import { art } from '../../art';
import { Button, Heading, Icon, Picture } from './controls';

// Normalized projected positions on the AB04 CAD views, independent of screen size.
const icons: Picture[] = ['ring','wifi','bt','air','radio','sliders','book'];
function DisplayExamples({ examples }: { examples: string[][] }) {
  const [index, select] = useState(0);
  const [name, src, tip] = examples[index];
  return <View className="oled">
    <View className="row">
      <View className="press displayFrame" aria-label={t("Next display example")} onClick={() => select((index+1)%examples.length)}>
        <Image key={name} className="fill" src={src} mode="aspectFit" />
      </View>
      <View className="expand">
        <Text className="legend">{t("OLED example")}</Text>
        <Text>{tip}</Text>
      </View>
    </View>
    <View className="row exampleControls">
      {examples.map(([label],i) => <Button label={label} key={label} variant={'tag expand' + (i === index ? ' chosen' : '')}
        tap={() => select(i)} />)}
    </View>
  </View>;
}
function Anatomy({ initial }: { initial: number }) {
  const parts = [
    { label: 'RESET', x: 47, y: 29.8, tip: t("The small white EN button above and left of the red button restarts AirBridge when released. Settings are kept.") },
    { label: t("Button"), x: 54.9, y: 31.9, tip: t("Tap to advance. Hold for 0.8 to under 2.4 seconds and release to select. Without a display, tap to pair. On 0.2.x a five-second hold can unlink the device.") },
    { label: t("Display"), x: 44.7, y: 46.9, tip: t("On QoS, hold for a second and release to see stats. Repeat for send delays. The IP appears only on the OLED Network page.") },
    { label: t("LED"), x: 24.6, y: 60.2, tip: t("Look in the second slot from the left. Fast blue means pairing, steady green means connected and fast cyan means streaming.") },
    { label: 'USB-C', x: 17.6, y: 78.7, tip: t("Power input on the left. Attach the antenna on the right before connecting USB-C.") },
    { label: t("Antenna"), x: 84.4, y: 13.8, tip: t("Connect a 2.4 GHz antenna on the right and keep it clear of metal.") },
  ];
  const [focus, setFocus] = useState(initial);
  const part = parts[focus];
  return <View className="anatomy">
    <View className="diagram">
      <Image mode="aspectFit" className="fill" src={art.rear} />
      {parts.map((p,i) => <View key={p.label} aria-label={t("Locate ") + p.label}
        className={'pin press' + (i === focus ? ' picked' : '')}
        style={{ top: p.y + '%', left: p.x + '%' }} onClick={() => setFocus(i)}>
        <View className="beacon" />
      </View>)}
    </View>
    <View className="row tags">
      {parts.map((p,i) => <Button key={p.label} label={p.label} variant={'tag' + (i === focus ? ' chosen' : '')}
        tap={() => setFocus(i)} />)}
    </View>
    <View className="tip" key={part.label}><Text className="strong">{part.label + '　'}</Text><Text>{part.tip}</Text></View>
  </View>;
}

type Props = { home: () => void; openPhones: () => void; openOutputs: () => void; openQuality: () => void; online: boolean; };
export function Manual({ home, openPhones, openOutputs, openQuality, online }: Props) {
  const network = [
    [t("Setup"), art.oled_setup, t("Slow orange flashes mean you can add AB04 in Tuya Smart.")],
    [t("Online"), art.oled_online, t("Example address only. Read the actual IP on the OLED Network page.")],
    [t("Rejoin"), art.oled_rejoin, t("Choose Wi-Fi setup. Cancel is selected by default. Confirming requests an unlink.")],
    [t("License"), art.oled_license, t("A unique device license is required. Restarting will not add one.")],
  ];
  const playback = [
    [t("Idle"), art.oled_ready, t("Choose Pair phone in the app or Bluetooth pairing on the device.")],
    [t("Pair"), art.oled_pairing, t("Blue flashes quickly. Connect to AirBridge before time runs out.")],
    [t("Connected"), art.oled_connected, t("Steady green. Select AirBridge for media output.")],
    [t("Stream"), art.oled_streaming, t("Cyan flashes quickly. On Playback, hold for a second and release for the input sample rate.")],
  ];
  const quality = [
    [t("Overview"), art.oled_qos, t("Check bitrate and buffer. LOSS is the send failure rate. GAP counts input underruns.")],
    [t("Stats"), art.oled_session, t("3,200 sent, none failed. ASK counts resend requests and RETX counts successful resends.")],
    [t("Delay"), art.oled_delay, t("8 MS is the upper bound. At least 95% of successful originals were under 8 ms late.")],
  ];
  const [section, select] = useState(-1);
  const guide = getGuide();
  const current = guide[section];
  useEffect(() => { pageScrollTo?.({ scrollTop: 0, duration: 0 }); }, [section]);
  return <View className="subpage manual">
    <Heading title={current ? current.title : t("Guide")} back={() => current ? select(-1) : home()} />
    <View key={section} className="bodyIn">
      {!current ? <View>
        <View className="row between kicker"><Text>AIRBRIDGE　/　AB04</Text><Text>{t("Tap a part to learn more")}</Text></View>
        <Anatomy initial={0} />
        {guide.map((g,i) => <View className="row entry press" key={g.title} onClick={() => select(i)}>
          <Icon name={icons[i]} /><Text className="expand">{g.title}</Text><Icon name="chev" size="tiny" />
        </View>)}
      </View> : <View>
        <View className="row progress">{guide.map((g,i) => <View key={g.title} className={'tick' + (i <= section ? ' read' : '')} />)}</View>
        <Text className="lead">{current.lead}</Text>
        {section === 0 ? <Anatomy initial={0} /> :
          section === 1 || section === 4 || section === 5 ?
            <DisplayExamples examples={section === 1 ? network : section === 4 ? playback : quality} /> :
          section === 3 ? <View className="row example">
            <Text>L</Text><Image className="demoBox" src={art.speaker} mode="aspectFit" /><Icon name="swap" />
            <Image className="demoBox" src={art.speaker} mode="aspectFit" /><Text>R</Text></View> :
          <Image mode="aspectFit" src={section === 2 ? art.device : art.front} className="drawing" />}
        {current.steps.map((text,i) => <View className="row step" key={i}>
          <Text className="num">{'0' + (i+1)}</Text><Text className="expand">{text}</Text>
        </View>)}
        <View className="note"><Text>{current.note}</Text></View>
        <View className="row guideButtons">
          {section === 5 ? <Button variant="muted expand" label={t("View audio quality")} tap={openQuality} /> :
            online && (section === 2 || section === 3) ?
            <Button variant="muted expand" label={section === 2 ? t("Manage phones") : t("Choose speaker")} tap={section === 2 ? openPhones : openOutputs} /> :
            <Button variant="muted expand" label={t("Back to panel")} tap={home} />}
          <Button label={section < guide.length - 1 ? t("Next section") : t("Contents")} variant="dark expand"
            tap={() => select(section < guide.length - 1 ? section + 1 : -1)} />
        </View>
      </View>}
    </View>
  </View>;
}
