import React, { useEffect, useRef, useState } from 'react';
import { View, Text, Image, device, getLaunchOptionsSync, getStorageSync, setStorageSync, pageScrollTo, showModal } from '@ray-js/ray';
import { Bridge, Command, initial, Kit, Model } from '../../devices/bridge';
import { art } from '../../art';
import { Button, Equalizer, Heading, Icon } from './controls';
import { AudioQuality, review } from './quality';
import { Manual } from './manual';

const links = { loading: '正在连接', missing: '未绑定', online: '在线', offline: '离线', error: '连接失败' };
const audio = { idle: '待机', connecting: '连接音箱中', streaming: '正在播放', testing: '声道测试中', error: '播放异常' };
const bt = { idle: '等待连接', pairing: '可配对', connected: '已连接', playing: '播放中' };
const working: Record<string, string> = {
  refresh: '同步中', history: '同步设备记录中', pair: '开启配对中', scan: '搜索音箱中', route: '正在保存音箱', channels: '正在请求测试',
  stop: '正在停止', connect: '正在连接', disconnect: '正在断开', prefer: '正在设置优先手机',
  forget: '正在移除手机', swap: '互换左右声道中', auto: '正在设置自动回连',
};
function launchId() {
  try {
    const { query } = getLaunchOptionsSync();
    return query && !query.groupId && typeof query.deviceId === 'string' ? query.deviceId : '';
  } catch { return ''; }
}
function confirm(title: string, content: string, text: string, action: () => void, danger = false) {
  showModal({
    title, content, confirmText: text, cancelText: '取消', cancelColor: '#646971', confirmColor: danger ? '#bb321f' : '#304ddc',
    success: res => { if (res.confirm) action(); },
  });
}

type Side = 'left' | 'right';
type Choice = { dual: boolean; left: string; right: string };
type Dispatch = (command: Command) => void;
type Page = 'home' | 'phones' | 'manual' | 'quality';
type Sheet = Side | 'info' | '';
const isPlaying = (s: Model['state']) => !!s && ['connecting','streaming','testing'].includes(s.audio);
function Phones({ m, send, back }: { m: Model; send: Dispatch; back: () => void }) {
  const s = m.state!;
  const connected = m.phones.some(p => p.connected) || s.bt === 'connected' || s.bt === 'playing';
  const pairing = s.bt === 'pairing';
  const full = m.phones.length >= 8;
  const locked = !!m.pending;
  return <View className="subpage">
    <Heading title="蓝牙手机" back={back} />
    <View className="bodyIn">
      <View className="pairArea">
        <View className={'radioMark' + (pairing ? ' pulse' : '')}><Icon name="bt" /></View>
        <Text className="pairTitle">{pairing ? '等待手机配对' : '添加新手机'}</Text>
        <Text className="copy">{full ? '已保存 8 部手机，请先忘记一部。' : connected ?
          '请先断开当前手机，再开启配对。' : '打开手机的蓝牙设置，选择 AirBridge。'}</Text>
        <Button label={pairing ? '剩余 ' + s.pair + ' 秒' : '开启配对'} variant="dark pairAction"
          disabled={locked || pairing || connected || full || isPlaying(s)} tap={() => send({ op: 'pair' })} />
      </View>
      <View className="row between auto">
        <View className="expand"><Text className="sub">自动回连</Text><Text className="copy">优先连接列表中的第一部手机</Text></View>
        <View className={'press switch' + (s.auto ? ' checked' : '') + (locked ? ' disabled' : '')}
          aria-label="自动回连" onClick={() => !locked && send({ op: 'auto', on: !s.auto })}><View className="knob" /></View>
      </View>
      <View className="row between kicker"><Text>已配对手机</Text><Text>{m.phones.length + ' / 8'}</Text></View>
      {!m.phones.length && <Text className="copy">配对后，手机会出现在这里。</Text>}
      {m.phones.map((item,i) => <View className="phoneItem" key={item.id}>
        <View className="row">
          <Icon name="phone" size="phoneIcon" />
          <View className="expand">
            <Text className="sub truncate">{item.name}</Text>
            <Text className={'copy' + (item.connected ? ' blue' : '')}>
              {(i === 0 ? '优先 · ' : '') + (item.connected ? bt[s.bt] : '未连接')}
            </Text>
          </View>
          <Button label={item.connected ? '断开' : '连接'} variant={item.connected ? 'muted compact' : 'dark compact'}
            disabled={locked || (!item.connected && (connected || pairing))}
            tap={() => send({ op: item.connected ? 'disconnect' : 'connect', id: item.id })} />
        </View>
        <View className="row phoneActions">
          {i !== 0 && <Button label="设为优先" variant="link" disabled={locked} tap={() => send({ op: 'prefer', id: item.id })} />}
          <Button label="忘记此手机" variant="link danger" disabled={locked}
            tap={() => confirm('忘记此手机？', '移除「' + item.name + '」后，需要重新配对才能再次连接。', '忘记',
              () => send({ op: 'forget', id: item.id }), true)} />
        </View>
      </View>)}
    </View>
  </View>;
}

function Cable({ side, live, on }: { side: Side; live: boolean; on: boolean }) {
  return <View className={'cable ' + side + (on ? ' wired' : '') + (live ? ' flowing' : '')}>
    <View className="inlet" /><View className="outlet" />
    {live && <View className="signal" />}
    <View className="end" />
  </View>;
}

export default function Home() {
  const [report, render] = useState(initial);
  const [remaining, setRemaining] = useState(0);
  const pair = report.state?.bt === 'pairing' ? report.state.pair : 0;
  useEffect(() => {
    setRemaining(pair);
    if (!pair) return;
    const deadline = Date.now() + pair * 1000;
    const timer = setInterval(() => {
      const left = Math.max(0, Math.ceil((deadline - Date.now()) / 1000));
      setRemaining(left);
      if (!left) clearInterval(timer);
    }, 1000);
    return () => clearInterval(timer);
  }, [pair]);
  const m = pair && report.state ? { ...report, state: { ...report.state, pair: remaining } } : report;
  const bridge = useRef<Bridge>();
  const [page, navigate] = useState<Page>('home');
  const [sheet, show] = useState<Sheet>('');
  const [draft, edit] = useState<Choice>();
  const [flip, turn] = useState(false);
  const [swapping, animate] = useState(false);
  const [flash, toast] = useState('');
  const s = m.state;
  useEffect(() => { pageScrollTo?.({ scrollTop: 0, duration: 0 }); }, [page]);
  const previous = useRef({ left: '', right: '' });
  useEffect(() => {
    const id = launchId();
    const key = 'airbridge.history.v2.' + id;
    const cache = id && typeof getStorageSync === 'function' && typeof setStorageSync === 'function'
      ? { load: () => getStorageSync({ key }), save: (data: string) => setStorageSync({ key, data }) }
      : undefined;
    const link = new Bridge(device as Kit, id, render, cache);
    bridge.current = link;
    link.start();
    return () => link.close();
  }, []);
  useEffect(() => {
    edit(undefined);
    if (!s) {
      previous.current = { left:'', right:'' };
      show(''); navigate(last => last === 'phones' ? 'home' : last);
      return;
    }
    const last = previous.current;
    previous.current = { left:s.left, right:s.right };
    const swapped = !!s.right && last.left === s.right && last.right === s.left;
    animate(swapped);
    if (swapped) {
      const timer = setTimeout(() => animate(false), 680);
      return () => clearTimeout(timer);
    }
  }, [s?.left, s?.right, m.link]);
  useEffect(() => {
    toast(m.notice);
    if (m.notice && !m.error) {
      const timer = setTimeout(() => toast(''), 2200);
      return () => clearTimeout(timer);
    }
  }, [m.notice, m.error]);
  const send: Dispatch = cmd => bridge.current?.send(cmd);
  const home = () => { navigate('home'); show(''); toast(''); };
  const openPhones = () => { show(''); navigate('phones'); toast(''); };
  const openQuality = () => { show(''); navigate('quality'); toast(''); };
  const online = m.link === 'online';
  const locked = !s || !!m.pending;
  const forwarding = isPlaying(s);
  const playing = s?.bt === 'playing';
  const busy = forwarding || playing;
  const testing = s?.audio === 'testing';
  const media = !locked && !!s?.rc && !testing && (s.bt === 'connected' || playing);
  const phone = m.phones.find(p => p.connected);
  const pick = draft || { dual: !!s?.right, left: s?.left || '', right: s?.right || '' };
  const known = (id: string) => m.speakers.some(item => item.id === id);
  const valid = m.scanned && known(pick.left) && (!pick.dual || (known(pick.right) && pick.left !== pick.right));
  const changed = pick.left !== s?.left || (pick.dual ? pick.right : '') !== s?.right || pick.dual !== !!s?.right;
  const live = !changed && (testing || s?.audio === 'streaming');
  const pulse = live || swapping || m.pending === 'route';
  const side = sheet === 'right' && pick.dual ? 'right' : 'left';
  const menu = (which: Side) => {
    navigate('home'); show(which); toast('');
    if (!locked && !busy && !m.scanned) send({ op:'scan' });
  };
  const choose = (id: string) => {
    const other = side === 'left' ? 'right' : 'left';
    edit({ ...pick, [side]: id, [other]: pick.dual && pick[other] === id ? pick[side] : pick[other] });
    show('');
  };
  const swap = () => {
    if (changed) edit({ ...pick, left:pick.right, right:pick.left });
    else send({ op:'swap' });
  };
  const speaker = (channel: Side) => {
    const id = pick[channel];
    const name = m.speakers.find(item => item.id === id)?.name ||
      (id === s?.left ? m.names[0] : id === s?.right ? m.names[1] : '');
    const tag = pick.dual ? channel === 'left' ? '左声道' : '右声道' : '双声道';
    return <View className={'press speaker ' + channel + (id ? '' : ' vacant') + (swapping ? ' crossing' : '')}
      onClick={() => menu(channel)} aria-label={tag}>
      <View className="speakerPhoto">
        {live && <View className="ripple" />}
        <Image className="fill" mode="aspectFit" src={art.speaker} />
        {id ? <Text className="sideTag">{pick.dual ? channel === 'left' ? 'L' : 'R' : 'LR'}</Text> :
          <View className="add"><Icon name="plus" /></View>}
      </View>
      <View className="row speakerName"><Text className="truncate">{id ? name || tag : '选择音箱'}</Text><Icon name="chev" size="tiny" /></View>
    </View>;
  };
  const stop = <Button label={testing ? '停止测试' : '停止转发'} variant="dark stop expand"
    icon="stop" disabled={locked} tap={() => send({ op:'stop' })} />;
  const refresh = () => online ? send({ op:'refresh' }) : bridge.current?.start();
  const wait = m.pending && working[m.pending];
  const notice = wait ? wait + '…' : flash;
  const diagnosed = s?.audio === 'error';
  const quality = s && review(s);
  const status = s && s.audio !== 'idle' ? quality?.caution ? quality.title : audio[s.audio] : links[m.link];
  return <View className={'screen' + (sheet ? ' modalOpen' : '')}>
    {page === 'manual' ? <Manual home={home} openQuality={openQuality} openPhones={openPhones} online={!!s} openOutputs={() => menu('left')} /> :
     page === 'quality' ? <AudioQuality m={m} back={home}
       refresh={() => online ? send({ op: 'refresh', quality: true }) : refresh()}
       phones={openPhones} outputs={menu} history={page => send({ op: 'history', page })}
       clearHistory={() => confirm('清空本机记录？', '只清除这部手机中的历史。设备上的摘要仍可同步。', '清空',
         () => bridge.current?.clearHistory(), true)} /> :
     page === 'phones' && s ? <Phones m={m} send={send} back={home} /> :
    <View className="main">
      <View className="row top">
        <View className="press" onClick={() => show('info')} aria-label="设备状态">
          <Text className="brand">AirBridge</Text>
        </View>
        <View className="expand press qualityLink" onClick={openQuality} aria-label="音频质量">
          <View className="row">
            <View className={'led' + (online ? ' on' : '') + (quality?.caution ? ' alert' : '')} />
            <Text className="status">{status}</Text>
          </View>
          <View className="row qualityLabel"><Text>音频质量</Text><Icon name="chev" size="tiny" /></View>
        </View>
        <Button icon="book" label="使用指南" hiddenLabel variant="circle" tap={() => { toast(''); navigate('manual'); }} />
        <Button icon="sliders" label="设备信息" hiddenLabel variant="circle" tap={() => show('info')} />
      </View>
      <View className="stage">
        <Image className="grid" mode="aspectFit" src={art.grid} />
        <View className="product press" aria-label="切换设备视角" onClick={() => turn(!flip)}>
          <Image className={'model' + (flip ? ' hiddenModel' : '')} mode="aspectFit" src={art.device} />
          <Image className={'model' + (!flip ? ' hiddenModel' : '')} mode="aspectFit" src={art.front} />
        </View>
        {s && <View key={pick.dual ? 'stereo' : 'mono'} className={'graph' + (pick.dual ? '' : ' single')}>
          <View className="wireBox">
            <Cable side="left" live={pulse} on={!!pick.left} />
            {pick.dual && <Cable side="right" live={pulse} on={!!pick.right} />}
            <View className="hub" />
          </View>
          <View className="row speakerRow">
            {speaker('left')}
            {pick.dual && <View className="swapSpace">
              <Button icon="swap" hiddenLabel label="互换左右" variant={'circle' + (swapping ? ' spin' : '')}
                disabled={locked || busy || !pick.left || !pick.right || swapping} tap={swap} />
            </View>}
            {pick.dual && speaker('right')}
          </View>
        </View>}
      </View>
      {!s ? <View className="unbound">
        <Text className="pairTitle">{m.link === 'offline' ? '设备暂时离线' : m.link === 'missing' ? '先添加 AirBridge' :
          m.link === 'loading' || m.pending ? '正在连接设备' : '尚未收到设备状态'}</Text>
        <Text className="lead">{m.link === 'offline' ? '请检查电源和网络。设备恢复在线后会自动同步。' :
          m.link === 'missing' ? '请从涂鸦 App 打开已绑定的设备。配网步骤和按键位置见使用指南。' :
          m.notice || '正在从 AirBridge 读取音箱和手机状态。'}</Text>
        <Button label="查看使用指南" variant="dark" tap={() => navigate('manual')} />
        {m.link !== 'missing' && <Button label="重新连接" variant="link" disabled={!!m.pending || m.link === 'loading'} tap={refresh} />}
      </View> : <View>
        <View className="row tools">
          {changed ? <>
            <Button variant="muted" label="取消调整" disabled={locked} tap={() => edit(undefined)} />
            {valid ? <Button variant="primary expand" label="保存音箱" disabled={locked || busy}
              tap={() => send({ op:'route', left:pick.left, right:pick.dual ? pick.right : '' })} /> :
              <Button variant="primary expand" label={pick.dual && known(pick.left) ? '选择右音箱' : '选择音箱'}
                disabled={locked} tap={() => menu(known(pick.left) && pick.dual ? 'right' : 'left')} />}
          </> : <>
            <Button icon="air" variant="tool expand" label={s.right ? '双音箱' : s.left ? '单音箱' : '设置音箱'} tap={() => menu('left')} />
            {!forwarding && <View className="divider" />}
            {forwarding ? stop : <Button icon="radio" label="声道测试" variant="tool expand"
              disabled={locked || busy || !s.left} tap={() => confirm('测试左右声道？',
                '请先调低音箱音量。已保存的音箱将播放约 6 秒的左右声道提示。','开始测试',() => send({ op:'channels' }))} />}
          </>}
        </View>
        {diagnosed && <Text className="warning">播放异常 {s.code}，请检查音箱连接。</Text>}
        {changed && busy && <Text className="warning">请先暂停手机，等转发结束后再保存。</Text>}
        <View className="dock">
          <View className="row source press" onClick={openPhones} aria-label="蓝牙手机">
            <View className="sourceMark"><Icon name="bt" /></View>
            <View className="expand">
              <Text className="sub truncate">{phone?.name || (s.bt === 'pairing' ? '等待手机配对' : '蓝牙手机')}</Text>
              <Text className="copy">{s.bt === 'pairing' ? '剩余 ' + s.pair + ' 秒' : s.bt === 'idle' ? '点此管理手机与配对' :
                !s.rc ? '遥控未就绪，请在手机上操作' : playing && s.audio === 'idle' ? '手机播放中 · 转发已停止' :
                '蓝牙 · ' + bt[s.bt]}</Text>
            </View>
            {playing && <Equalizer />}
            <Icon name="chev" size="arrow" />
          </View>
          <View className="row transport">
            <Button label="上一首" hiddenLabel icon="prev" variant="skip" disabled={!media} tap={() => send({ op:'prev' })} />
            <Button label={playing ? '暂停' : '播放'} hiddenLabel icon={playing ? 'pause' : 'play'}
              variant="play" disabled={!media || (!s.left && !playing)} tap={() => send({ op:playing ? 'pause' : 'play' })} />
            <Button label="下一首" hiddenLabel icon="next" variant="skip" disabled={!media} tap={() => send({ op:'next' })} />
          </View>
        </View>
      </View>}
    </View>}
    {!!sheet && <View className="overlay">
      <View className="shade" onClick={() => show('')} />
      <View className="sheet">
        <View className="row between sheetHeading">
          <Text className="sectionTitle">{sheet === 'info' ? '设备信息' : 'AirPlay 音箱'}</Text>
          <Button label="关闭" icon="close" hiddenLabel variant="circle muted" tap={() => show('')} />
        </View>
        {sheet === 'info' ? <View>
          <Image mode="aspectFit" src={art.front} className="drawing" />
          {[['型号','AirBridge AB04'],['设备',links[m.link]],['Wi-Fi 信号',s && s.rssi < 0 ? s.rssi + ' dBm' : '—'],
            ['音频输出',s ? audio[s.audio] + (diagnosed ? ' · ' + s.code : '') : '—'],
            ['原包未发出',s ? String(s.lost) : '—'],['蓝牙遥控',s?.rc ? '已就绪' : '未连接']].map(([k,v]) =>
            <View key={k} className="row between stat"><Text>{k}</Text><Text className="strong">{v}</Text></View>)}
          <Button label="音频质量" variant="muted fullBtn" icon="radio" tap={openQuality} />
          <Button label="刷新" variant="muted fullBtn" icon="redo" disabled={!!m.pending || m.link === 'loading'} tap={refresh} />
        </View> : <View>
          <View className="row segment">
            {[false,true].map(dual => <Button key={String(dual)} label={dual ? '双音箱' : '单音箱'}
              variant={'segmentBtn expand' + (pick.dual === dual ? ' selected' : '')}
              disabled={busy || locked} tap={() => {
                edit({ ...pick, dual, right:pick.right === pick.left ? '' : pick.right });
                show(dual && pick.left && !pick.right ? 'right' : dual ? side : 'left');
              }} />)}
          </View>
          {busy ? <View>
            <Text className="lead">调整音箱前，请先暂停手机播放，等转发结束。</Text>
            {playing && media && <Button label="暂停手机" variant="dark" tap={() => send({ op:'pause' })} />}
            {forwarding && <View className="row fullBtn">{stop}</View>}
          </View> : <View>
            {pick.dual && <View className="row sides">
              <Button label="左声道" variant={'sideChoice expand' + (side === 'left' ? ' active' : '')} tap={() => show('left')} />
              <Button label="右声道" variant={'sideChoice expand' + (side === 'right' ? ' active' : '')} tap={() => show('right')} />
            </View>}
            <View className="row between scan">
              <Text className="copy">{pick.dual ? '每个声道选择一只音箱' : '一只音箱播放左右声道'}</Text>
              <Button icon="redo" variant="link" label={m.pending === 'scan' ? '搜索中…' : m.scanned ? '重新搜索' : '搜索音箱'}
                disabled={locked} tap={() => send({ op:'scan' })} />
            </View>
            {m.scanned && !m.speakers.length && <Text className="lead">未发现音箱。请确认音箱已开启，并与 AirBridge 在同一局域网。</Text>}
            <View className="results">
              {m.scanned && m.speakers.map((item,i) => {
                const other = pick.dual && pick[side === 'left' ? 'right' : 'left'] === item.id;
                const same = m.speakers.some((x,j) => j !== i && x.name === item.name);
                return <View key={item.id} className="row result press" onClick={() => !locked && choose(item.id)}>
                  <Icon name="box" />
                  <Text className="expand truncate">{item.name + (same ? ' · ' + (i+1) : '')}</Text>
                  {other && <Text className="copy">{pick[side] ? '互换左右' : '移到本侧'}</Text>}
                  {item.id === pick[side] && <Icon name="check" />}
                </View>;
              })}
            </View>
            <Button label="完成选择" variant="dark fullBtn" disabled={locked} tap={() => show('')} />
          </View>}
        </View>}
      </View>
    </View>}
    {!!notice && !!s && page !== 'manual' && !(sheet && m.pending === 'scan') &&
      <View className={'toast' + (m.error ? ' bad' : '')} onClick={() => toast('')}><Text>{notice}</Text></View>}
  </View>;
}
