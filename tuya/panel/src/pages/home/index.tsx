import { t, setLocale } from '../../i18n';
import React, { useEffect, useRef, useState } from 'react';
import { getSystemInfoSync, getAppInfo, onAppShow, offAppShow, View, Text, Image, device, getLaunchOptionsSync, getStorageSync, setStorageSync, pageScrollTo, showModal } from '@ray-js/ray';
import { Bridge, Command, initial, Kit, Model } from '../../devices/bridge';
import { art } from '../../art';
import { Button, Equalizer, Heading, Icon } from './controls';
import { AudioQuality, review } from './quality';
import { Manual } from './manual';

const bluetooth = () => ( { idle: t("Waiting"), pairing: t("Pairing open"), connected: t("Connected"), playing: t("Playing") });
function launchId() {
  try {
    const { query } = getLaunchOptionsSync();
    return query && !query.groupId && typeof query.deviceId === 'string' ? query.deviceId : '';
  } catch { return ''; }
}
function confirm(title: string, content: string, text: string, action: () => void, danger = false) {
  showModal({
    title, content, confirmText: text, cancelText: t("Cancel"), cancelColor: '#646971', confirmColor: danger ? '#bb321f' : '#304ddc',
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
    <Heading title={t("Phones")} back={back} />
    <View className="bodyIn">
      <View className="pairArea">
        <View className={'radioMark' + (pairing ? ' pulse' : '')}><Icon name="bt" /></View>
        <Text className="pairTitle">{pairing ? t("Waiting for a phone") : t("Pair a phone")}</Text>
        <Text className="copy">{full ? t("Eight phones saved. Forget one to add another.") : connected ?
          t("Disconnect the current phone before pairing.") : t("Select AirBridge in your phone’s Bluetooth settings.")}</Text>
        <Button label={pairing ? t("Time left: ") + s.pair + t(" s") : t("Pair phone")} variant="dark pairAction"
          disabled={locked || pairing || connected || full || isPlaying(s)} tap={() => send({ op: 'pair' })} />
      </View>
      <View className="row between auto">
        <View className="expand"><Text className="sub">{t("Auto-reconnect")}</Text><Text className="copy">{t("Try the first phone in the list first.")}</Text></View>
        <View className={'press switch' + (s.auto ? ' checked' : '') + (locked ? ' disabled' : '')}
          aria-label={t("Auto-reconnect")} onClick={() => !locked && send({ op: 'auto', on: !s.auto })}><View className="knob" /></View>
      </View>
      <View className="row between kicker"><Text>{t("Paired phones")}</Text><Text>{m.phones.length + ' / 8'}</Text></View>
      {!m.phones.length && <Text className="copy">{t("Paired phones will appear here.")}</Text>}
      {m.phones.map((item,i) => <View className="phoneItem" key={item.id}>
        <View className="row">
          <Icon name="phone" size="phoneIcon" />
          <View className="expand">
            <Text className="sub truncate">{item.name}</Text>
            <Text className={'copy' + (item.connected ? ' blue' : '')}>
              {(i === 0 ? t("Preferred · ") : '') + (item.connected ? bluetooth()[s.bt] : t("Disconnected"))}
            </Text>
          </View>
          <Button label={item.connected ? t("Disconnect") : t("Connect")} variant={item.connected ? 'muted compact' : 'dark compact'}
            disabled={locked || (!item.connected && (connected || pairing))}
            tap={() => send({ op: item.connected ? 'disconnect' : 'connect', id: item.id })} />
        </View>
        <View className="row phoneActions">
          {i !== 0 && <Button label={t("Prefer")} variant="link" disabled={locked} tap={() => send({ op: 'prefer', id: item.id })} />}
          <Button label={t("Forget phone")} variant="link danger" disabled={locked}
            tap={() => confirm(t("Forget this phone?"), t("You’ll need to pair “") + item.name + t("” again to reconnect."), t("Forget"),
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

function systemLanguage() {
  try { return getSystemInfoSync?.()?.language; } catch { return undefined; }
}

export default function Home() {
  const [locale, updateLocale] = useState(() => setLocale(systemLanguage()));
  useEffect(() => {
    let generation = 0;
    const refreshLanguage = () => {
      const request = ++generation;
      const apply = (value?: string) => {
        if (request !== generation) return;
        updateLocale(setLocale(typeof value === 'string' && value.trim() ? value : systemLanguage()));
      };
      try {
        if (typeof getAppInfo !== 'function') return apply();
        getAppInfo({ success: info => apply(info?.language), fail: () => apply() });
      } catch { apply(); }
    };
    refreshLanguage();
    onAppShow?.(refreshLanguage);
    return () => { generation++; offAppShow?.(refreshLanguage); };
  }, []);
  const links = { loading: t("Connecting"), missing: t("Not linked"), online: t("Online"), offline: t("Offline"), error: t("Connection failed") };
  const audio = { idle: t("Idle"), connecting: t("Connecting speakers"), streaming: t("Now playing"), testing: t("Testing channels"), error: t("Playback error") };
  const working: Record<string, string> = {
    refresh: t("Syncing"), history: t("Syncing sessions"), pair: t("Starting pairing"), scan: t("Finding speakers"), route: t("Saving speakers"), channels: t("Requesting test"),
    stop: t("Stopping"), connect: t("Connecting"), disconnect: t("Disconnecting"), prefer: t("Setting preferred phone"),
    forget: t("Removing phone"), swap: t("Swapping channels"), auto: t("Updating reconnect settings"),
  };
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
    const tag = pick.dual ? channel === 'left' ? t("Left") : t("Right") : t("Stereo");
    return <View className={'press speaker ' + channel + (id ? '' : ' vacant') + (swapping ? ' crossing' : '')}
      onClick={() => menu(channel)} aria-label={tag}>
      <View className="speakerPhoto">
        {live && <View className="ripple" />}
        <Image className="fill" mode="aspectFit" src={art.speaker} />
        {id ? <Text className="sideTag">{pick.dual ? channel === 'left' ? 'L' : 'R' : 'LR'}</Text> :
          <View className="add"><Icon name="plus" /></View>}
      </View>
      <View className="row speakerName"><Text className="truncate">{id ? name || tag : t("Choose speaker")}</Text><Icon name="chev" size="tiny" /></View>
    </View>;
  };
  const stop = <Button label={testing ? t("Stop test") : t("Stop stream")} variant="dark stop expand"
    icon="stop" disabled={locked} tap={() => send({ op:'stop' })} />;
  const refresh = () => online ? send({ op:'refresh' }) : bridge.current?.start();
  const wait = m.pending && working[m.pending];
  const notice = wait ? wait + '…' : flash;
  const diagnosed = s?.audio === 'error';
  const quality = s && review(s);
  const status = s && s.audio !== 'idle' ? quality?.caution ? quality.title : audio[s.audio] : links[m.link];
  return <View className={'screen' + (locale === 'en' ? ' english' : '') + (sheet ? ' modalOpen' : '')}>
    {page === 'manual' ? <Manual home={home} openQuality={openQuality} openPhones={openPhones} online={!!s} openOutputs={() => menu('left')} /> :
     page === 'quality' ? <AudioQuality m={m} back={home}
       refresh={() => online ? send({ op: 'refresh', quality: true }) : refresh()}
       phones={openPhones} outputs={menu} history={page => send({ op: 'history', page })}
       clearHistory={() => confirm(t("Clear local history?"), t("This clears only this phone. You can still sync summaries from AirBridge."), t("Clear"),
         () => bridge.current?.clearHistory(), true)} /> :
     page === 'phones' && s ? <Phones m={m} send={send} back={home} /> :
    <View className="main">
      <View className="row top">
        <View className="press" onClick={() => show('info')} aria-label={t("Device status")}>
          <Text className="brand">AirBridge</Text>
        </View>
        <View className="expand press qualityLink" onClick={openQuality} aria-label={t("Audio quality")}>
          <View className="row">
            <View className={'led' + (online ? ' on' : '') + (quality?.caution ? ' alert' : '')} />
            <Text className="status">{status}</Text>
          </View>
          <View className="row qualityLabel"><Text>{t("Audio quality")}</Text><Icon name="chev" size="tiny" /></View>
        </View>
        <Button icon="book" label={t("Guide")} hiddenLabel variant="circle" tap={() => { toast(''); navigate('manual'); }} />
        <Button icon="sliders" label={t("Device info")} hiddenLabel variant="circle" tap={() => show('info')} />
      </View>
      <View className="stage">
        <Image className="grid" mode="aspectFit" src={art.grid} />
        <View className="product press" aria-label={t("Change device view")} onClick={() => turn(!flip)}>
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
              <Button icon="swap" hiddenLabel label={t("Swap channels")} variant={'circle' + (swapping ? ' spin' : '')}
                disabled={locked || busy || !pick.left || !pick.right || swapping} tap={swap} />
            </View>}
            {pick.dual && speaker('right')}
          </View>
        </View>}
      </View>
      {!s ? <View className="unbound">
        <Text className="pairTitle">{m.link === 'offline' ? t("Device offline") : m.link === 'missing' ? t("Add AirBridge first") :
          m.link === 'loading' || m.pending ? t("Connecting to AirBridge") : t("Waiting for device status")}</Text>
        <Text className="lead">{m.link === 'offline' ? t("Check power and Wi-Fi. Sync resumes when AirBridge reconnects.") :
          m.link === 'missing' ? t("Open your linked device in Tuya Smart. See the guide for setup and button locations.") :
          m.notice || t("Reading speaker and phone settings.")}</Text>
        <Button label={t("Open guide")} variant="dark" tap={() => navigate('manual')} />
        {m.link !== 'missing' && <Button label={t("Reconnect")} variant="link" disabled={!!m.pending || m.link === 'loading'} tap={refresh} />}
      </View> : <View>
        <View className="row tools">
          {changed ? <>
            <Button variant="muted" label={t("Discard")} disabled={locked} tap={() => edit(undefined)} />
            {valid ? <Button variant="primary expand" label={t("Save speakers")} disabled={locked || busy}
              tap={() => send({ op:'route', left:pick.left, right:pick.dual ? pick.right : '' })} /> :
              <Button variant="primary expand" label={pick.dual && known(pick.left) ? t("Choose right") : t("Choose speaker")}
                disabled={locked} tap={() => menu(known(pick.left) && pick.dual ? 'right' : 'left')} />}
          </> : <>
            <Button icon="air" variant="tool expand" label={s.right ? t("Dual") : s.left ? t("Single") : t("Set speakers")} tap={() => menu('left')} />
            {!forwarding && <View className="divider" />}
            {forwarding ? stop : <Button icon="radio" label={t("Test channels")} variant="tool expand"
              disabled={locked || busy || !s.left} tap={() => confirm(t("Test left and right?"),
                t("Lower the speaker volume first. The saved speakers will play six seconds of channel cues."),t("Start test"),() => send({ op:'channels' }))} />}
          </>}
        </View>
        {diagnosed && <Text className="warning">{t("Playback error")} {s.code}{t(". Check the speaker connection.")}</Text>}
        {changed && busy && <Text className="warning">{t("Pause playback and wait for streaming to stop before saving.")}</Text>}
        <View className="dock">
          <View className="row source press" onClick={openPhones} aria-label={t("Phones")}>
            <View className="sourceMark"><Icon name="bt" /></View>
            <View className="expand">
              <Text className="sub truncate">{phone?.name || (s.bt === 'pairing' ? t("Waiting for a phone") : t("Phones"))}</Text>
              <Text className="copy">{s.bt === 'pairing' ? t("Time left: ") + s.pair + t(" s") : s.bt === 'idle' ? t("Manage phones and pairing") :
                !s.rc ? t("Use the controls on your phone") : playing && s.audio === 'idle' ? t("Phone playing · Stream stopped") :
                t("Bluetooth · ") + bluetooth()[s.bt]}</Text>
            </View>
            {playing && <Equalizer />}
            <Icon name="chev" size="arrow" />
          </View>
          <View className="row transport">
            <Button label={t("Previous")} hiddenLabel icon="prev" variant="skip" disabled={!media} tap={() => send({ op:'prev' })} />
            <Button label={playing ? t("Pause") : t("Play")} hiddenLabel icon={playing ? 'pause' : 'play'}
              variant="play" disabled={!media || (!s.left && !playing)} tap={() => send({ op:playing ? 'pause' : 'play' })} />
            <Button label={t("Next")} hiddenLabel icon="next" variant="skip" disabled={!media} tap={() => send({ op:'next' })} />
          </View>
        </View>
      </View>}
    </View>}
    {!!sheet && <View className="overlay">
      <View className="shade" onClick={() => show('')} />
      <View className="sheet">
        <View className="row between sheetHeading">
          <Text className="sectionTitle">{sheet === 'info' ? t("Device info") : t("AirPlay speakers")}</Text>
          <Button label={t("Close")} icon="close" hiddenLabel variant="circle muted" tap={() => show('')} />
        </View>
        {sheet === 'info' ? <View>
          <Image mode="aspectFit" src={art.front} className="drawing" />
          {[[t("Model"),'AirBridge AB04'],[t("Device"),links[m.link]],[t("Wi-Fi signal"),s && s.rssi < 0 ? s.rssi + ' dBm' : '—'],
            [t("Audio output"),s ? audio[s.audio] + (diagnosed ? ' · ' + s.code : '') : '—'],
            [t("Unsent originals"),s ? String(s.lost) : '—'],[t("Remote control"),s?.rc ? t("Ready") : t("Disconnected")]].map(([k,v]) =>
            <View key={k} className="row between stat"><Text>{k}</Text><Text className="strong">{v}</Text></View>)}
          <Button label={t("Audio quality")} variant="muted fullBtn" icon="radio" tap={openQuality} />
          <Button label={t("Refresh")} variant="muted fullBtn" icon="redo" disabled={!!m.pending || m.link === 'loading'} tap={refresh} />
        </View> : <View>
          <View className="row segment">
            {[false,true].map(dual => <Button key={String(dual)} label={dual ? t("Dual") : t("Single")}
              variant={'segmentBtn expand' + (pick.dual === dual ? ' selected' : '')}
              disabled={busy || locked} tap={() => {
                edit({ ...pick, dual, right:pick.right === pick.left ? '' : pick.right });
                show(dual && pick.left && !pick.right ? 'right' : dual ? side : 'left');
              }} />)}
          </View>
          {busy ? <View>
            <Text className="lead">{t("Pause playback on your phone and wait for streaming to stop before changing speakers.")}</Text>
            {playing && media && <Button label={t("Pause phone")} variant="dark" tap={() => send({ op:'pause' })} />}
            {forwarding && <View className="row fullBtn">{stop}</View>}
          </View> : <View>
            {pick.dual && <View className="row sides">
              <Button label={t("Left")} variant={'sideChoice expand' + (side === 'left' ? ' active' : '')} tap={() => show('left')} />
              <Button label={t("Right")} variant={'sideChoice expand' + (side === 'right' ? ' active' : '')} tap={() => show('right')} />
            </View>}
            <View className="row between scan">
              <Text className="copy">{pick.dual ? t("One speaker per channel") : t("One speaker plays both channels")}</Text>
              <Button icon="redo" variant="link" label={m.pending === 'scan' ? t("Searching…") : m.scanned ? t("Rescan") : t("Find speakers")}
                disabled={locked} tap={() => send({ op:'scan' })} />
            </View>
            {m.scanned && !m.speakers.length && <Text className="lead">{t("No speakers found. Check that they are on and share the same network as AirBridge.")}</Text>}
            <View className="results">
              {m.scanned && m.speakers.map((item,i) => {
                const other = pick.dual && pick[side === 'left' ? 'right' : 'left'] === item.id;
                const same = m.speakers.some((x,j) => j !== i && x.name === item.name);
                return <View key={item.id} className="row result press" onClick={() => !locked && choose(item.id)}>
                  <Icon name="box" />
                  <Text className="expand truncate">{item.name + (same ? ' · ' + (i+1) : '')}</Text>
                  {other && <Text className="copy">{pick[side] ? t("Swap channels") : t("Move here")}</Text>}
                  {item.id === pick[side] && <Icon name="check" />}
                </View>;
              })}
            </View>
            <Button label={t("Done")} variant="dark fullBtn" disabled={locked} tap={() => show('')} />
          </View>}
        </View>}
      </View>
    </View>}
    {!!notice && !!s && page !== 'manual' && !(sheet && m.pending === 'scan') &&
      <View className={'toast' + (m.error ? ' bad' : '')} onClick={() => toast('')}><Text>{notice}</Text></View>}
  </View>;
}
