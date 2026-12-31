import React, { useEffect, useState } from 'react';
import { Image, Text, View, pageScrollTo } from '@ray-js/ray';
import { guide } from '../../guide';
import { art } from '../../art';
import { Button, Heading, Icon, Picture } from './controls';

// Normalized projected positions on the AB04 CAD views, independent of screen size.
const parts = [
  { label: 'RESET', x: 47, y: 29.8, tip: '红键左上方的白色小键。按一下重启，网络和配对记录都会保留。' },
  { label: '红键', x: 54.9, y: 31.9, tip: '先断开手机，短按开启配对。换网络时才需按住 5 秒，松开后重新配网。' },
  { label: '屏幕', x: 44.7, y: 46.9, tip: '查看联网状态、配对剩余时间和音箱。图中是示例，当前状态请看设备。' },
  { label: '灯条', x: 24.6, y: 60.2, tip: '左侧第二条栅缝。蓝色可配对，绿色已连接，青绿色正在转发音频。' },
  { label: 'USB-C', x: 17.6, y: 78.7, tip: '左侧接口用于供电。先接好右侧天线，再接 USB-C 电源。' },
  { label: '天线', x: 84.4, y: 13.8, tip: '右端接 2.4 GHz 天线。让天线远离金属遮挡，减少播放中断。' },
];
const icons: Picture[] = ['ring','wifi','bt','air','radio','book'];
const network = [
  ['配网', art.oled_setup, '橙灯亮起，打开涂鸦 App 添加设备。'],
  ['在线', art.oled_online, '已联网。在面板选择音箱，屏幕末行是示例地址。'],
  ['换网', art.oled_rejoin, '按满 5 秒看到此提示。松开会清除网络并请求解绑。'],
  ['未授权', art.oled_license, '需写入专属设备授权，重启无法解决。'],
];
const playback = [
  ['待机', art.oled_ready, '音箱已保存。短按红键开放手机配对。'],
  ['配对', art.oled_pairing, '蓝灯亮起，在倒计时结束前从手机连接 AirBridge。'],
  ['已连接', art.oled_connected, '绿灯亮起。把 AirBridge 选为手机的媒体输出。'],
  ['转发', art.oled_streaming, '青绿灯亮起。屏幕显示音频采样率和输出模式。'],
];
function DisplayExamples({ wifi }: { wifi: boolean }) {
  const examples = wifi ? network : playback;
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

type Props = { home: () => void; openPhones: () => void; openOutputs: () => void; online: boolean; };
export function Manual({ home, openPhones, openOutputs, online }: Props) {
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
          section === 1 || section === 4 ? <DisplayExamples wifi={section === 1} /> :
          section === 3 ? <View className="row example">
            <Text>L</Text><Image className="demoBox" src={art.speaker} mode="aspectFit" /><Icon name="swap" />
            <Image className="demoBox" src={art.speaker} mode="aspectFit" /><Text>R</Text></View> :
          <Image mode="aspectFit" src={section === 2 ? art.device : art.front} className="drawing" />}
        {current.steps.map((text,i) => <View className="row step" key={i}>
          <Text className="num">{'0' + (i+1)}</Text><Text className="expand">{text}</Text>
        </View>)}
        <View className="note"><Text>{current.note}</Text></View>
        <View className="row guideButtons">
          {online && (section === 2 || section === 3) ?
            <Button variant="muted expand" label={section === 2 ? '管理手机' : '选择音箱'} tap={section === 2 ? openPhones : openOutputs} /> :
            <Button variant="muted expand" label="回到面板" tap={home} />}
          <Button label={section < guide.length - 1 ? '下一节' : '返回目录'} variant="dark expand"
            tap={() => select(section < guide.length - 1 ? section + 1 : -1)} />
        </View>
      </View>}
    </View>
  </View>;
}
