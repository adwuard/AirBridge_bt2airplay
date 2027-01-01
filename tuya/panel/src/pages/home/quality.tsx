import React from 'react';
import { Text, View } from '@ray-js/ray';
import type { DeviceState, Model, Session } from '../../devices/bridge';
import { Button, Heading, Icon, Picture } from './controls';
import { two, duration, SessionDistribution, TrendPlot } from './charts';

type Review = { icon: Picture; title: string; advice: string[]; caution?: boolean };
const transmitting = (s: DeviceState) => s.audio === 'streaming' || s.audio === 'testing';

export function review(s: DeviceState): Review {
  if (!s.left) return { icon:'air', title:'未选择音箱', advice:['先选择一只音箱，或分别设置左、右声道。'] };
  if (s.audio === 'error') return { icon:'air', title:'播放异常', caution:true,
    advice:['错误码 ' + s.code + '。请确认音箱已开机并与 AirBridge 在同一局域网，再重新选择音箱。'] };
  if (s.audio === 'connecting') return { icon:'air', title:'连接音箱中', advice:['开始发送音频后，可在这里查看传输状况。'] };
  if (!transmitting(s)) {
    if (s.bt === 'playing') return { icon:'radio', title:'转发已停止', advice:['手机仍在播放。先暂停，再播放即可恢复转发。'] };
    if (s.bt === 'connected') return { icon:'radio', title:'等待播放', advice:['在手机上播放音频，即可查看从蓝牙输入到音箱的传输状况。'] };
    return { icon:'bt', title:s.bt === 'pairing' ? '等待配对' : '手机未连接',
      advice:['请在手机的蓝牙设置中连接 AirBridge，并选为媒体输出。'] };
  }
  if (!s.q) return { icon:'ring', title:'基础状态', advice:['设备未提供详细统计。更新固件后可查看编码、码率和最近的传输状况。'] };

  // Only the device's recent flags describe this window. Session counters
  // can stay nonzero long after an interruption has cleared.
  const flags = s.q[9];
  const advice: string[] = [];
  if (flags & 2) advice.push('输入缓冲曾耗尽。将手机靠近 AirBridge，让天线远离金属遮挡。');
  if (flags & 1) advice.push('有原始音频包未能发出。把 AirBridge 移近路由器，减少同时传输的大文件。');
  if (flags & 4) advice.push('音箱请求过补发。若反复卡顿，请检查音箱的 Wi-Fi 覆盖。');
  if (flags) return {
    icon: flags & 1 ? 'wifi' : flags & 2 ? 'bt' : 'air', caution:true, advice,
    title: (flags & 2) && (flags & 5) ? '输入与输出波动' :
      flags & 1 ? '发送丢包' : flags & 2 ? '输入欠载' : '音箱请求补发',
  };
  if (!s.q[0] || !s.q[4]) return { icon:'radio', title:'等待传输数据', advice:['暂时没有足够的发包数据，请稍后刷新。'] };
  if (s.rssi <= -75) return { icon:'wifi', title:'Wi-Fi 信号弱', caution:true,
    advice:['暂未报告丢包或欠载。若播放不连贯，请缩短 AirBridge 与路由器的距离。'] };
  return { icon:'radio', title:'传输平稳', advice:['未报告输入欠载、原包发送失败或音箱补发请求。'] };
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
    ['原包已发送', sent + ' 包'], ['原包未发出', lost + ' 包'], ['发送失败率', failureRate(sent, lost)],
    ['请求补发', requests + ' 包'], ['成功补发', resent + ' 包'],
    ['输入缓冲欠载', gaps + ' 次'], ['最大迟发', late + ' ms'],
  ];
  if (record) {
    rows.push(['平均净码率', record.avgKbps > 0 ? record.avgKbps + ' kbps' : '—'],
      ['最低缓冲', record.minBuffer >= 0 ? record.minBuffer + ' ms' : '—'],
      ['临时发送受阻', record.busy + ' 次']);
    if (record.dual) {
      const us = record.maxUs;
      rows.push(['双路最大发包间隔', record.sent - record.unmatched < 2 ? '—' :
        us < 1000 ? us + ' μs' : Number((us / 1000).toFixed(2)) + ' ms'],
      ['间隔超过 7.98 ms', record.over + ' 对'], ['仅一侧发出', record.unmatched + ' 对'],
      ['双路校时包已发出', record.rounds + ' 轮'], ['校时包发送超时', record.misses + ' 轮']);
    }
  }
  return <View>
    <Rows rows={rows} />
    <Text className="copy footnote">发送失败率按未发出的原包占全部原包的比例计算。最大迟发指发送比计划晚了多久。</Text>
    {record?.dual && <Text className="copy footnote">双路统计合计两只音箱的包数。发包间隔只反映同一帧的左右包交给网络栈的时间差，无法据此判断音箱的出声时间差。</Text>}
  </View>;
}

function Transmission({ s }: { s: DeviceState }) {
  const [open, expand] = React.useState(false);
  const q = s.q;
  const live = transmitting(s);
  return <View className="measurements">
    {q && <View className="row qualityMetrics">
      <View className="expand"><Text className="copy">AirPlay 编码</Text>
        <Text className="sub">{live ? codec(q[0]) : '—'}</Text></View>
      <View className="expand"><Text className="copy">{s.right ? '双路总净码率' : '输出净码率'}</Text>
        <Text className="sub">{live && q[2] ? q[2] + ' kbps' : '—'}</Text></View>
      <View className="expand"><Text className="copy">PCM 缓冲</Text>
        <Text className="sub">{s.bt === 'playing' && s.audio !== 'testing' ? q[3] + ' ms' : '—'}</Text></View>
    </View>}
    <View className="row press totals" aria-label={open ? '收起传输统计' : '展开传输统计'}
      aria-expanded={open} onClick={() => expand(!open)}>
      <Icon name="sliders" size="tiny" />
      <Text className="expand">{live ? '本次传输统计' : '设备上报的传输统计'}</Text>
      <Icon name="chev" size={'arrow toggleDetail' + (open ? ' down' : '')} />
    </View>
    {open && <View className="bodyIn">
      {q ? <Counters sent={q[4]} lost={s.lost} requests={q[5]} resent={q[6]} gaps={q[7]} late={q[8]} record={s.stats} /> :
        <View><Rows rows={[['原包未发出', s.lost + ' 包']]} />
          <Text className="copy">设备只提供原包发送失败数，详细统计需要新版固件。</Text></View>}
    </View>}
  </View>;
}

function Trends({ m }: { m: Model }) {
  const current = m.link === 'online' ? m.state?.stats : undefined;
  const latest = current ? m.history.find(item => item.id === current.id) || current :
    m.history.find(item => item.points.length);
  return <View className="bodyIn">
    {m.link === 'offline' && <Text className="copy noSamples">设备已离线，仅显示留存的采样。</Text>}
    {latest?.points.length ? <View>
      <View className="row between kicker">
        <Text>{current ? '本次转发' : '最近有采样的转发'}</Text>
        <Text>{duration(latest.seconds) + ' · ' + latest.points.length + ' 个采样点'}</Text>
      </View>
      <TrendPlot key={latest.id} points={latest.points} />
      <Text className="copy footnote">播放中每 5 分钟上报，结束时补报一次，也可手动刷新。每次转发最多保留最近 60 个采样点。双路净码率按两路合计，编码和音频内容都会影响读数。</Text>
    </View> : <Text className="lead">暂无趋势数据。用手机播放音频后，面板会在收到采样时更新。</Text>}
  </View>;
}

function source(item: Session) {
  if (!item.at) return '设备回填';
  const d = new Date(item.at);
  return '本机 · ' + two(d.getMonth()+1) + '/' + two(d.getDate()) + ' ' + two(d.getHours()) + ':' + two(d.getMinutes());
}
function History({ m, history, clearHistory }: Pick<QualityProps,'m'|'history'|'clearHistory'>) {
  const [opened, setOpened] = React.useState<number | null>(null);
  const items = m.history.slice(0,30);
  const blocked = m.link !== 'online' || !!m.pending;
  const next = m.historyPage+1;
  return <View className="bodyIn">
    <View className="row between">
      <Button label={m.pending === 'history' ? '同步中' : '同步设备记录'} variant="link" icon="redo"
        disabled={blocked} tap={() => history(0)} />
      <Button label="清空本机" variant="link danger" disabled={!items.length || !!m.pending} tap={clearHistory} />
    </View>
    {m.link === 'offline' && <Text className="copy">设备已离线，联网后可同步设备记录。</Text>}
    {!m.state && m.error && !!m.notice && m.link !== 'offline' && <Text className="copy danger">{m.notice}</Text>}
    <Text className="copy footnote">{m.historyLocal ? '本机最多保留 30 次转发，日期为本机首次收到采样的时间。' :
      '本机存储不可用，退出面板后可能无法保留记录。'}设备回填只含摘要，清空本机不会删除设备上的记录。</Text>
    {!items.length && <Text className="lead">暂无转发记录。可以先播放音频，或同步设备记录。</Text>}
    {items.map((item, i) => {
      const open = item.id === opened;
      const current = m.link === 'online' && item.id === m.state?.stats?.id && !item.ended;
      return <View key={item.id} className="session">
        <View className="row press sessionHeader" aria-label={(open ? '收起记录 ' : '查看记录 ') + (i+1)}
          aria-expanded={open} onClick={() => setOpened(open ? null : item.id)}>
          <View className="expand">
            <Text className="sessionTitle">{(item.dual ? '双音箱' : '单音箱') + ' · ' + codec(item.codec)}</Text>
            <Text className="copy">{source(item) + (current ? ' · 转发中' : '')}</Text>
          </View>
          <View className="sessionRight">
            <Text className="strong">{duration(item.seconds)}</Text>
            <Text className="copy">{'未发出 ' + item.lost + ' 包'}</Text>
          </View>
          <Icon name="chev" size={'arrow toggleDetail' + (open ? ' down' : '')} />
        </View>
        {open && <View className="bodyIn sessionDetails">
          <SessionDistribution record={item} />
          {item.points.length ? <TrendPlot points={item.points} /> :
            <Text className="copy noSamples">这条记录没有逐次采样，无法绘制趋势。</Text>}
          <View className="row between kicker">
            <Text>传输统计</Text><Text>{item.rate ? '蓝牙输入 · ' + item.rate / 1000 + ' kHz' : ''}</Text>
          </View>
          <Counters sent={item.sent} lost={item.lost} requests={item.requests}
            resent={item.resent} gaps={item.gaps} late={item.late} record={item} />
        </View>}
      </View>;
    })}
    {next > 0 && next < Math.min(m.historyPages,6) &&
      <Button label="读取更早记录" disabled={blocked} variant="muted fullBtn" tap={() => history(next)} />}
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
    const channel = s.right ? side === 'left' ? '左声道' : '右声道' : '双声道';
    return <Connection icon="box" name={id ? name || '已选音箱' : '选择音箱'}
      branch={s.right ? side : undefined}
      detail={'AirPlay · ' + channel} label={'查看' + channel + '音箱'} tap={() => outputs(side)}
      status={!id ? '未设置' : live ? '发送中' : s.audio === 'connecting' ? '连接中' : '已配置'} live={!!id && live} />;
  };
  return <View className="subpage quality">
    <Heading title="音频质量" back={back}>
      <Button label="刷新" icon="redo" hiddenLabel variant="circle" disabled={!!m.pending || m.link === 'loading' || m.link === 'missing'} tap={refresh} />
    </Heading>
    <View className="row segment qualityTabs">{['概览','趋势','历史'].map((label,i) =>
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
          <Text className="copy">{testing ? '声道测试' : live ? '音频转发' : '设备状态'}{live && s.q ? ' · 本次同步区间' : ''}</Text>
        </View>
      </View>
      <View className="advice" key={summary.advice.join('')}>
        {summary.advice.map(text => <Text className="suggestion" key={text}>{text}</Text>)}
      </View>
      {s.audio === 'streaming' && (s.stats ? <View>
        <Text className="copy syncNote">播放中每 5 分钟上报，结束时补报一次。手动刷新可提前查看上次同步以来的情况。</Text>
        <SessionDistribution key={s.stats.id} record={s.stats} />
      </View> : <Text className="copy noSamples">尚未收到本次转发的迟发分布。</Text>)}
      <View className="row between kicker"><Text>连接链路</Text><Text>{s.right ? '双音箱' : s.left ? '单音箱' : '未设置输出'}</Text></View>
      <View className={'qualityPath' + (s.right ? ' pathDual' : '')}>
        <Connection icon="phone" name={phone ? phone.name : '蓝牙手机'} detail={hz ? 'SBC · ' + hz / 1000 + ' kHz' : '蓝牙输入'}
          status={testing ? '测试时停用' : playing ? '播放中' : hasPhone ? '已连接' : '未连接'} live={playing && !testing}
          label="管理蓝牙手机" tap={phones} connector={playing && !testing} />
        <Connection icon="wifi" name="AirBridge" detail={s.rssi < 0 ? 'Wi-Fi · ' + s.rssi + ' dBm' : 'Wi-Fi · 信号未知'}
          status={testing ? '本机测试音' : live ? '转发中' : s.audio === 'connecting' ? '连接中' : '在线'} live={live} connector={live} />
        {speaker('left')}
        {!!s.right && speaker('right')}
      </View>
      <Text className="copy ipHint">设备 IP 只在机身 OLED 屏幕显示。新版可单击红键翻到「网络」页查看。</Text>
      <Transmission s={s} />
    </View> : <View className="bodyIn">
      <Text className="lead">{m.link === 'offline' ? '设备已离线，重新联网后会自动同步。' :
        m.link === 'missing' ? '请先从涂鸦 App 打开已绑定的 AirBridge。' : m.notice || '正在读取设备状态…'}</Text>
    </View>}
  </View>;
}
