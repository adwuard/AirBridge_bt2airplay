import { t } from '../../i18n';
import React from 'react';
import { Text, View } from '@ray-js/ray';
import type { DeviceState, Model, Session } from '../../devices/bridge';
import { Button, Heading, Icon, Picture } from './controls';
import { two, duration, SessionDistribution, TrendPlot } from './charts';

type Review = { icon: Picture; title: string; advice: string[]; caution?: boolean };
const transmitting = (s: DeviceState) => s.audio === 'streaming' || s.audio === 'testing';

export function review(s: DeviceState): Review {
  if (!s.left) return { icon:'air', title:t("No speaker selected"), advice:[t("Select one speaker or assign separate left and right speakers.")] };
  if (s.audio === 'error') return { icon:'air', title:t("Playback error"), caution:true,
    advice:[t("Error ") + s.code + t(". Check power and Wi-Fi on both devices, then select the speaker again.")] };
  if (s.audio === 'connecting') return { icon:'air', title:t("Connecting speakers"), advice:[t("Start playback to see stream health here.")] };
  if (!transmitting(s)) {
    if (s.bt === 'playing') return { icon:'radio', title:t("Stream stopped"), advice:[t("Your phone is still playing. Pause and resume to restart the stream.")] };
    if (s.bt === 'connected') return { icon:'radio', title:t("Ready to play"), advice:[t("Start playback on your phone to check the path from Bluetooth to the speakers.")] };
    return { icon:'bt', title:s.bt === 'pairing' ? t("Waiting for pairing") : t("No phone connected"),
      advice:[t("Connect to AirBridge in Bluetooth settings and select it for media output.")] };
  }
  if (!s.q) return { icon:'ring', title:t("Basic status"), advice:[t("Update the firmware for codec, bitrate and detailed stream statistics.")] };

  // Only the device's recent flags describe this window. Session counters
  // can stay nonzero long after an interruption has cleared.
  const flags = s.q[9];
  const advice: string[] = [];
  if (flags & 2) advice.push(t("The input buffer ran dry. Move your phone closer and keep the antenna clear of metal."));
  if (flags & 1) advice.push(t("Some packets could not be sent. Move AirBridge closer to the router and reduce other traffic."));
  if (flags & 4) advice.push(t("A speaker requested a resend. If playback stutters, check the speaker’s Wi-Fi signal."));
  if (flags) return {
    icon: flags & 1 ? 'wifi' : flags & 2 ? 'bt' : 'air', caution:true, advice,
    title: (flags & 2) && (flags & 5) ? t("Input and output issues") :
      flags & 1 ? t("Send failures") : flags & 2 ? t("Input underrun") : t("Resends requested"),
  };
  if (!s.q[0] || !s.q[4]) return { icon:'radio', title:t("Waiting for data"), advice:[t("Too few packets to assess. Refresh shortly.")] };
  if (s.rssi <= -75) return { icon:'wifi', title:t("Weak Wi-Fi"), caution:true,
    advice:[t("No failures or underruns reported. If playback stutters, move AirBridge closer to the router.")] };
  return { icon:'radio', title:t("Stable stream"), advice:[t("No input underruns, send failures or resend requests reported.")] };
}

type QualityProps = {
  m: Model; back: () => void; refresh: () => void;
  phones: () => void; outputs: (side: 'left' | 'right') => void;
  history: (page: number) => void; clearHistory: () => void;
};

function Connection({ icon, name, detail, status, live, label, tap, connector, branch }: {
  icon: Picture; name: string; detail: string; status: string; live: boolean;
  label?: string; tap?: () => void;
  connector?: boolean;
  branch?: 'left' | 'right';
}) {
  return <View className={'row pathNode' + (live ? ' pathLive' : '') + (tap ? ' press' : '') + (branch ? ' pathBranch' : '')}
    aria-label={label} onClick={tap}>
    {branch && <View className="branchWire" />}
    {branch === 'left' && <View className="branchLeg" />}
    {connector !== undefined && <View className={'pathLine' + (connector ? ' pathFlow' : '')}>
      {connector && <View className="pathDot" />}
    </View>}
    <View className="pathIcon"><Icon name={icon} /></View>
    <View className="expand">
      <Text className="pathName">{name}</Text>
      <Text className="copy">{detail}</Text>
    </View>
    <Text className="pathState">{status}</Text>
    {tap && <Icon name="chev" size="tiny" />}
  </View>;
}

const codec = (n: number) => ['', 'L16', 'ALAC'][n] || '—';
function failureRate(sent: number, lost: number) {
  if (!sent && !lost) return '—';
  const rate = 100 * lost / (sent + lost);
  return rate > 0 && rate < .01 ? '<0.01%' : rate.toFixed(2) + '%';
}
function Rows({ rows }: { rows: string[][] }) {
  return <View>{rows.map(([k,v]) =>
    <View className="row between stat" key={k}><Text>{k}</Text><Text className="strong">{v}</Text></View>)}</View>;
}
function Counters({ sent, lost, requests, resent, gaps, late, record }: {
  sent: number; lost: number; requests: number; resent: number; gaps: number; late: number; record?: Session;
}) {
  const rows = [
    [t("Originals sent"), sent + t(" pkts")], [t("Unsent originals"), lost + t(" pkts")], [t("Send failure rate"), failureRate(sent, lost)],
    [t("Resend requests"), requests + t(" pkts")], [t("Resent"), resent + t(" pkts")],
    [t("Input underruns"), gaps + t(" events")], [t("Max delay"), late + ' ms'],
  ];
  if (record) {
    rows.push([t("Mean bitrate"), record.avgKbps > 0 ? record.avgKbps + ' kbps' : '—'],
      [t("Min buffer"), record.minBuffer >= 0 ? record.minBuffer + ' ms' : '—'],
      [t("Send stalls"), record.busy + t(" events")]);
    if (record.dual) {
      const us = record.maxUs;
      rows.push([t("Max L/R send gap"), record.sent - record.unmatched < 2 ? '—' :
        us < 1000 ? us + ' μs' : Number((us / 1000).toFixed(2)) + ' ms'],
      [t("Gap over 7.98 ms"), record.over + t(" pairs")], [t("One side only"), record.unmatched + t(" pairs")],
      [t("Stereo sync rounds"), record.rounds + t(" rounds")], [t("Sync timeouts"), record.misses + t(" rounds")]);
    }
  }
  return <View>
    <Rows rows={rows} />
    <Text className="copy footnote">{t("The failure rate counts unsent originals out of all originals. Max delay is the longest wait past the scheduled send time.")}</Text>
    {record?.dual && <Text className="copy footnote">{t("Totals include both speakers. The L/R gap measures local sends of the same frame. It cannot measure the difference in playback time.")}</Text>}
  </View>;
}

function Transmission({ s }: { s: DeviceState }) {
  const [open, expand] = React.useState(false);
  const q = s.q;
  const live = transmitting(s);
  return <View className="measurements">
    {q && <View className="row qualityMetrics">
      <View className="expand"><Text className="copy">{t("AirPlay codec")}</Text>
        <Text className="sub">{live ? codec(q[0]) : '—'}</Text></View>
      <View className="expand"><Text className="copy">{s.right ? t("Combined bitrate") : t("Output bitrate")}</Text>
        <Text className="sub">{live && q[2] ? q[2] + ' kbps' : '—'}</Text></View>
      <View className="expand"><Text className="copy">{t("PCM buffer")}</Text>
        <Text className="sub">{s.bt === 'playing' && s.audio !== 'testing' ? q[3] + ' ms' : '—'}</Text></View>
    </View>}
    <View className="row press totals" aria-label={open ? t("Hide stream stats") : t("Show stream stats")}
      aria-expanded={open} onClick={() => expand(!open)}>
      <Icon name="sliders" size="tiny" />
      <Text className="expand">{live ? t("Session stats") : t("Device stats")}</Text>
      <Icon name="chev" size={'arrow toggleDetail' + (open ? ' down' : '')} />
    </View>
    {open && <View className="bodyIn">
      {q ? <Counters sent={q[4]} lost={s.lost} requests={q[5]} resent={q[6]} gaps={q[7]} late={q[8]} record={s.stats} /> :
        <View><Rows rows={[[t("Unsent originals"), s.lost + t(" pkts")]]} />
          <Text className="copy">{t("Only the failed send count is available. Update the firmware for details.")}</Text></View>}
    </View>}
  </View>;
}

function Trends({ m }: { m: Model }) {
  const current = m.link === 'online' ? m.state?.stats : undefined;
  const latest = current ? m.history.find(item => item.id === current.id) || current :
    m.history.find(item => item.points.length);
  return <View className="bodyIn">
    {m.link === 'offline' && <Text className="copy noSamples">{t("Offline. Showing saved samples.")}</Text>}
    {latest?.points.length ? <View>
      <View className="row between kicker">
        <Text>{current ? t("Current stream") : t("Last sampled stream")}</Text>
        <Text>{duration(latest.seconds) + ' · ' + latest.points.length + t(" samples")}</Text>
      </View>
      <TrendPlot key={latest.id} points={latest.points} />
      <Text className="copy footnote">{t("Sync runs every five minutes during playback, on stop and on refresh. Up to 60 recent samples are kept per session. Bitrate includes both streams and varies by codec and content.")}</Text>
    </View> : <Text className="lead">{t("Play audio on your phone. Trends will appear as samples arrive.")}</Text>}
  </View>;
}

function source(item: Session) {
  if (!item.at) return t("From device");
  const d = new Date(item.at);
  return t("Local · ") + two(d.getMonth()+1) + '/' + two(d.getDate()) + ' ' + two(d.getHours()) + ':' + two(d.getMinutes());
}
function History({ m, history, clearHistory }: Pick<QualityProps,'m'|'history'|'clearHistory'>) {
  const [opened, setOpened] = React.useState<number | null>(null);
  const items = m.history.slice(0,30);
  const blocked = m.link !== 'online' || !!m.pending;
  const next = m.historyPage+1;
  return <View className="bodyIn">
    <View className="row between">
      <Button label={m.pending === 'history' ? t("Syncing") : t("Sync history")} variant="link" icon="redo"
        disabled={blocked} tap={() => history(0)} />
      <Button label={t("Clear local")} variant="link danger" disabled={!items.length || !!m.pending} tap={clearHistory} />
    </View>
    {m.link === 'offline' && <Text className="copy">{t("Offline. Reconnect to sync sessions.")}</Text>}
    {!m.state && m.error && !!m.notice && m.link !== 'offline' && <Text className="copy danger">{m.notice}</Text>}
    <Text className="copy footnote">{m.historyLocal ? t("This phone keeps 30 sessions. Dates show when each session was first seen.") :
      t("Local storage unavailable. History may be lost when you close the panel.")}{t("Device history contains summaries only. Clearing this phone leaves device history intact.")}</Text>
    {!items.length && <Text className="lead">{t("No sessions yet. Play audio or sync history.")}</Text>}
    {items.map((item, i) => {
      const open = item.id === opened;
      const current = m.link === 'online' && item.id === m.state?.stats?.id && !item.ended;
      return <View key={item.id} className="session">
        <View className="row press sessionHeader" aria-label={(open ? t("Collapse session ") : t("Open session ")) + (i+1)}
          aria-expanded={open} onClick={() => setOpened(open ? null : item.id)}>
          <View className="expand">
            <Text className="sessionTitle">{(item.dual ? t("Dual") : t("Single")) + ' · ' + codec(item.codec)}</Text>
            <Text className="copy">{source(item) + (current ? t(" · Live") : '')}</Text>
          </View>
          <View className="sessionRight">
            <Text className="strong">{duration(item.seconds)}</Text>
            <Text className="copy">{t("Unsent: ") + item.lost + t(" pkts")}</Text>
          </View>
          <Icon name="chev" size={'arrow toggleDetail' + (open ? ' down' : '')} />
        </View>
        {open && <View className="bodyIn sessionDetails">
          <SessionDistribution record={item} />
          {item.points.length ? <TrendPlot points={item.points} /> :
            <Text className="copy noSamples">{t("No trend available for this summary.")}</Text>}
          <View className="row between kicker">
            <Text>{t("Stream stats")}</Text><Text>{item.rate ? t("Bluetooth input · ") + item.rate / 1000 + ' kHz' : ''}</Text>
          </View>
          <Counters sent={item.sent} lost={item.lost} requests={item.requests}
            resent={item.resent} gaps={item.gaps} late={item.late} record={item} />
        </View>}
      </View>;
    })}
    {next > 0 && next < Math.min(m.historyPages,6) &&
      <Button label={t("Load older sessions")} disabled={blocked} variant="muted fullBtn" tap={() => history(next)} />}
  </View>;
}

export function AudioQuality({ m, back, refresh, phones, outputs, history, clearHistory }: QualityProps) {
  const [tab, setTab] = React.useState(0);
  const s = m.state;
  const summary = s && review(s);
  const playing = s?.bt === 'playing';
  const hasPhone = playing || s?.bt === 'connected';
  const phone = hasPhone && m.phones.find(p => p.connected);
  const testing = s?.audio === 'testing';
  const live = !!s && transmitting(s);
  const hz = !testing && playing && s?.q?.[1];
  const speaker = (side: 'left' | 'right') => {
    if (!s) return null;
    const id = s[side];
    const name = m.speakers.find(item => item.id === id)?.name || m.names[side === 'left' ? 0 : 1];
    const channel = s.right ? side === 'left' ? t("Left") : t("Right") : t("Stereo");
    return <Connection icon="box" name={id ? name || t("Selected speakers") : t("Choose speaker")}
      branch={s.right ? side : undefined}
      detail={'AirPlay · ' + channel} label={t("View ") + channel + t(" speakers")} tap={() => outputs(side)}
      status={!id ? t("Not set") : live ? t("Sending") : s.audio === 'connecting' ? t("Linking") : t("Configured")} live={!!id && live} />;
  };
  return <View className="subpage quality">
    <Heading title={t("Audio quality")} back={back}>
      <Button label={t("Refresh")} icon="redo" hiddenLabel variant="circle" disabled={!!m.pending || m.link === 'loading' || m.link === 'missing'} tap={refresh} />
    </Heading>
    <View className="row segment qualityTabs">{[t("Overview"),t("Trends"),t("History")].map((label,i) =>
      <Button key={label} label={label} variant={'expand segmentBtn' + (tab === i ? ' selected' : '')} tap={() => setTab(i)} />)}
    </View>
    {tab === 2 ? <History m={m} history={history} clearHistory={clearHistory} /> : tab === 1 ? <Trends m={m} /> :
    s && summary && m.link === 'online' ? <View className="bodyIn">
      <View className="row assessment" aria-live="polite">
        <View className={'reviewIcon' + (summary.caution ? ' caution' : '')}>
          <Icon name={summary.icon} />
        </View>
        <View className="expand">
          <Text className="qualityTitle">{summary.title}</Text>
          <Text className="copy">{testing ? t("Test channels") : live ? t("Audio stream") : t("Device status")}{live && s.q ? t(" · Since last sync") : ''}</Text>
        </View>
      </View>
      <View className="advice" key={summary.advice.join('')}>
        {summary.advice.map(text => <Text className="suggestion" key={text}>{text}</Text>)}
      </View>
      {s.audio === 'streaming' && (s.stats ? <View>
        <Text className="copy syncNote">{t("Sync runs every five minutes during playback and again on stop. Refresh for an earlier update.")}</Text>
        <SessionDistribution key={s.stats.id} record={s.stats} />
      </View> : <Text className="copy noSamples">{t("Waiting for the first delay report.")}</Text>)}
      <View className="row between kicker"><Text>{t("Audio path")}</Text><Text>{s.right ? t("Dual") : s.left ? t("Single") : t("No output")}</Text></View>
      <View className={'qualityPath' + (s.right ? ' pathDual' : '')}>
        <Connection icon="phone" name={phone ? phone.name : t("Phones")} detail={hz ? 'SBC · ' + hz / 1000 + ' kHz' : t("Bluetooth input")}
          status={testing ? t("Off during test") : playing ? t("Playing") : hasPhone ? t("Connected") : t("Disconnected")} live={playing && !testing}
          label={t("Manage Bluetooth phones")} tap={phones} connector={playing && !testing} />
        <Connection icon="wifi" name="AirBridge" detail={s.rssi < 0 ? 'Wi-Fi · ' + s.rssi + ' dBm' : t("Wi-Fi · Unknown")}
          status={testing ? t("Test tone") : live ? t("Streaming") : s.audio === 'connecting' ? t("Linking") : t("Online")} live={live} connector={live} />
        {speaker('left')}
        {!!s.right && speaker('right')}
      </View>
      <Text className="copy ipHint">{t("The IP address appears only on the OLED. Tap the red button until you reach Network.")}</Text>
      <Transmission s={s} />
    </View> : <View className="bodyIn">
      <Text className="lead">{m.link === 'offline' ? t("Offline. Sync will resume automatically.") :
        m.link === 'missing' ? t("Open the linked AirBridge device in Tuya Smart.") : m.notice || t("Reading status…")}</Text>
    </View>}
  </View>;
}
