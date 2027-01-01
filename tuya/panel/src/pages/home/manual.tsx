import React, { useEffect, useState } from 'react';
import { Image, Text, View, pageScrollTo } from '@ray-js/ray';
import { guide } from '../../guide';
import { art } from '../../art';
import { Button, Heading, Icon, Picture } from './controls';

// Normalized projected positions on the AB04 CAD views, independent of screen size.
const parts = [
  { label: 'RESET', x: 47, y: 29.8, tip: '红键左上方的白色小键，接 EN。按下即复位，松开重启，保留设置。日常无需按。' },
  { label: '红键', x: 54.9, y: 31.9, tip: '有屏时单击翻页，按满 0.8 秒、未满 2.4 秒松开确认。无屏单击配对。旧版 0.2.x 按住 5 秒松开会请求解绑。' },
  { label: '屏幕', x: 44.7, y: 46.9, tip: '在 QoS 页按约 1 秒松开看统计，再按一次同样时长看迟发分布。本机 IP 只在 OLED 网络页显示。' },
  { label: '灯条', x: 24.6, y: 60.2, tip: '左侧第二条栅缝。蓝色快闪可配对，绿色常亮已连手机，青色快闪正在转发。' },
  { label: 'USB-C', x: 17.6, y: 78.7, tip: '左侧接口用于供电。先接好右侧天线，再接 USB-C 电源。' },
  { label: '天线', x: 84.4, y: 13.8, tip: '右端接 2.4 GHz 天线。让天线远离金属遮挡，减少播放中断。' },
];
const icons: Picture[] = ['ring','wifi','bt','air','radio','sliders','book'];
const network = [
  ['配网', art.oled_setup, '橙灯慢闪，在涂鸦 App 添加 AB04。'],
  ['在线', art.oled_online, '图中为示例地址。实际 IP 请看 OLED 的网络页。'],
  ['换网', art.oled_rejoin, '请在菜单选「重新配网」。默认取消，确认后才会请求解绑。'],
  ['未授权', art.oled_license, '需写入专属设备授权，重启无法解决。'],
];
const playback = [
  ['待机', art.oled_ready, '点面板「开启配对」，或在机身菜单选「蓝牙配对」。'],
  ['配对', art.oled_pairing, '蓝灯快闪，在倒计时结束前从手机连接 AirBridge。'],
  ['已连接', art.oled_connected, '绿灯亮起。把 AirBridge 选为手机的媒体输出。'],
  ['转发', art.oled_streaming, '青色快闪。在播放页按约 1 秒松开可看输入采样率。'],
];
const quality = [
  ['概览', art.oled_qos, '看净码率和缓冲。LOSS 是未发出比例，GAP 是蓝牙输入欠载次数。'],
  ['统计', art.oled_session, '已发 3200 包，未发出 0 包。ASK 与 RETX 分别是补发请求和成功补发数。'],
  ['分布', art.oled_delay, '图中的 8 MS 是档位上限，至少 95% 的成功原包迟发不足 8 毫秒。'],
];
function DisplayExamples({ examples }: { examples: typeof playback }) {
  const [index, select] = useState(0);
  const [name, src, tip] = examples[index];
  return <View className="oled">
    <View className="row">
      <View className="press displayFrame" aria-label="切换屏幕示例" onClick={() => select((index+1)%examples.length)}>
        <Image key={name} className="fill" src={src} mode="aspectFit" />
      </View>
      <View className="expand">
        <Text className="legend">OLED 屏幕示例</Text>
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
  const [focus, setFocus] = useState(initial);
  const part = parts[focus];
  return <View className="anatomy">
    <View className="diagram">
      <Image mode="aspectFit" className="fill" src={art.rear} />
      {parts.map((p,i) => <View key={p.label} aria-label={'定位' + p.label}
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
  const [section, select] = useState(-1);
  const current = guide[section];
  useEffect(() => { pageScrollTo?.({ scrollTop: 0, duration: 0 }); }, [section]);
  return <View className="subpage manual">
    <Heading title={current ? current.title : '使用指南'} back={() => current ? select(-1) : home()} />
    <View key={section} className="bodyIn">
      {!current ? <View>
        <View className="row between kicker"><Text>AIRBRIDGE　/　AB04</Text><Text>点选部件查看说明</Text></View>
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
          {section === 5 ? <Button variant="muted expand" label="查看音频质量" tap={openQuality} /> :
            online && (section === 2 || section === 3) ?
            <Button variant="muted expand" label={section === 2 ? '管理手机' : '选择音箱'} tap={section === 2 ? openPhones : openOutputs} /> :
            <Button variant="muted expand" label="回到面板" tap={home} />}
          <Button label={section < guide.length - 1 ? '下一节' : '返回目录'} variant="dark expand"
            tap={() => select(section < guide.length - 1 ? section + 1 : -1)} />
        </View>
      </View>}
    </View>
  </View>;
}
