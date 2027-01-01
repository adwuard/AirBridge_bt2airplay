import { t } from '../../i18n';
import React from 'react';
import { Text, View } from '@ray-js/ray';
import type { Point, Session } from '../../devices/bridge';
import { Button } from './controls';

export const two = (n: number) => (n < 10 ? '0' : '') + n;
export const duration = (seconds: number) =>
  (seconds >= 3600 ? Math.floor(seconds / 3600) + ':' : '') +
  two(Math.floor(seconds / 60) % 60) + ':' + two(seconds % 60);

function Scale({ ticks, unit = '' }: { ticks: number[]; unit?: string }) {
  const tick = (n: number) => {
    const [scale, suffix] = Math.abs(n) >= 1e9 ? [1e9,'G'] as const :
      Math.abs(n) >= 1e6 ? [1e6,'M'] as const : Math.abs(n) >= 10000 ? [1000,'k'] as const : [1,''] as const;
    return String(Number((n / scale).toFixed(2))) + suffix;
  };
  return <View className="scale">{ticks.map((value, i) =>
    <View key={i} className="rule" style={{ top: (100 * i / (ticks.length - 1)) + '%' }}>
      <Text className="tickLabel">{tick(value) + unit}</Text>
    </View>)}</View>;
}
// Percentages are rounded on the wire. P95 is an approximate bucket, never
// an exact time, and excludes original packets that were never sent.
const ranges = ['0–2','2–4','4–8','8–16','16–32','≥32'];
const pct = (n: number) => n > 0 && n < .01 ? '<0.01%' : Number(n.toFixed(2)) + '%';
function Distribution({ values }: { values: number[] }) {
  const [choice, choose] = React.useState<number | null>(null);
  const total = values.reduce((sum,n) => sum+n, 0);
  if (values.length !== ranges.length || !total)
    return <Text className="meterHint noSamples">{t("No send delay samples yet.")}</Text>;
  let cumulative = 0;
  const p95 = values.findIndex(n => (cumulative += n) >= total * .95);
  const i = choice ?? p95;
  const late = values.slice(3).reduce((sum,n) => sum+n, 0);
  return <View>
    <View className="row between meterSummary">
      <Text className="meterHint">{t("P95 ≈ ") + ranges[p95] + t(" ms")}</Text>
      <Text className="lateText">{t("≥8 ms ≈ ") + pct(late)}</Text>
    </View>
    <View className="plot distribution">
      <Scale ticks={[100,75,50,25,0]} unit="%" />
      <View className="tailZone" />
      <View className="delayDivider"><Text className="delayTag">8 ms</Text></View>
      <View className="columns">
        {values.map((level,j) => <View key={j}
          className={'band press' + (i === j ? ' focused' : '') + (j >= 3 ? ' lateBand' : '') + (j >= 4 ? ' severe' : '')}
          onClick={() => choose(j)} aria-label={t("Delay ") + ranges[j] + t(" ms, about ") + pct(level)}>
          <View className="column" style={{ height: level + '%', minHeight: level ? '2px' : '0' }} />
          <Text className="bandLabel">{ranges[j]}</Text>
        </View>)}
      </View>
    </View>
    <View className="row between meterReadout">
      <Text>{t("Delay ") + ranges[i] + ' ms'}</Text>
      <Text className={i >= 3 ? 'lateText' : 'reading'}>{t("About ") + pct(values[i])}</Text>
    </View>
    <Text className="meterHint">{t("Orange covers 8 to under 16 ms. Red starts at 16 ms. Tap a bar for its share.")}</Text>
    <Text className="meterNote">{t("Delay is measured against the local send schedule. It excludes network travel and speaker latency.")}</Text>
  </View>;
}
export function SessionDistribution({ record }: { record: Session }) {
  return <View className="instrument">
    <View className="row between">
      <Text className="meterName">{t("Packet delay")}</Text>
      <Text className="meterHint">{t("Session · ") + duration(record.seconds)}</Text>
    </View>
    <Distribution values={record.bands} />
  </View>;
}

function trendScale(max: number) {
  const ideal = Math.max(1, max / 4);
  const power = Math.pow(10, Math.floor(Math.log10(ideal)));
  const step = Math.ceil(([1, 1.25, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10].find(n => n*power >= ideal) || 10) * power);
  return [4,3,2,1,0].map(n => n*step);
}
const windowSize = 12;
export function TrendPlot({ points }: { points: Point[] }) {
  const metrics: [keyof Point, string, string, string][] = [
    ['kbps', t("Bitrate"), 'kbps', t("Output bitrate")],
    ['buffer', t("Buffer"), 'ms', t("Input buffer")],
    ['rssi', 'RSSI', 'dBm', t("Wi-Fi signal")],
    ['lost', t("Loss"), t("pkts"), t("Unsent originals to date")],
  ];
  // Visual guides only. The radio, buffering and cloud cadence are unchanged.
  const [metric, setMetric] = React.useState(0);
  const [page, setPage] = React.useState(0);
  const [picked, select] = React.useState<Point | null>(null);
  const [field, , unit, heading] = metrics[metric];
  const end = Math.max(1, points.length - page * windowSize);
  const slice = points.slice(Math.max(0, end - windowSize), end);
  const selection = picked && slice.includes(picked) ? picked : slice[slice.length-1];
  const value = (p: Point) => {
    const n = p[field];
    return Number.isFinite(n) && (field === 'rssi' ? n < 0 : n >= 0) ? n : null;
  };
  const values = slice.map(value).filter((n): n is number => n !== null);
  // Use one scale across the stored session so paging cannot change the comparison.
  const all = points.map(value).filter((n): n is number => n !== null);
  const steps = field === 'rssi' ? (Math.min(...all) < -100 ? [-30,-55,-80,-105,-130] : [-20,-40,-60,-80,-100]) :
    trendScale(Math.max(field === 'buffer' ? 1200 : 1, ...all));
  if (field === 'rssi' && Math.max(...all) > steps[0]) {
    steps.splice(0, steps.length, 0,-35,-70,-105,-140);
  }
  const bottom = steps[steps.length-1], top = steps[0];
  const average = Math.round(all.reduce((sum,n) => sum+n, 0) / Math.max(1,all.length));
  const line = field === 'kbps' ? average : field === 'buffer' ? 600 : field === 'rssi' ? -75 : null;
  const critical = field === 'buffer' ? 300 : field === 'rssi' ? -85 : null;
  const previousLoss = (p: Point) => {
    const index = points.indexOf(p);
    return index > 0 ? Math.max(0,p.lost - points[index-1].lost) : null;
  };
  const severity = (p: Point) => {
    const n = value(p);
    if (n === null) return '';
    if (field === 'buffer') return n < 300 ? 'severe' : n < 600 ? 'watch' : '';
    if (field === 'rssi') return n <= -85 ? 'severe' : n <= -75 ? 'watch' : '';
    return field === 'lost' && previousLoss(p) ? 'severe' : '';
  };
  const guide =
    field === 'buffer' ? t("Orange at 600 ms, red at 300 ms. Less audio in reserve raises the risk of a dropout.") :
    field === 'rssi' ? t("Orange at −75 dBm, red at −85 dBm. Lower readings mean a weaker signal.") : t("Red marks new send failures since the previous sample.");
  const state = (p: Point) => {
    if (value(p) === null) return '';
    if (field === 'kbps') return t("Mean ") + average + ' kbps';
    if (field === 'lost') return previousLoss(p) === null ? t("First sample") : t("New: ") + previousLoss(p) + t(" pkts");
    return severity(p) === 'severe' ? (field === 'rssi' ? t("Very weak") : t("Low buffer")) :
      severity(p) === 'watch' ? (field === 'rssi' ? t("Weak signal") : t("Watch buffer")) : t("In range");
  };
  const read = (p: Point) => value(p) === null ? t("No reading") : value(p) + ' ' + unit;
  const gap = (i: number) => i > 0 && slice[i].seconds - slice[i-1].seconds > 310;
  const turn = (next: number) => { setPage(next); select(null); };
  if (!selection) return <Text className="copy noSamples">{t("No samples yet.")}</Text>;
  return <View>
    <View className="row metricBar">{metrics.map(([,label],i) => <Button key={i} label={label}
      variant={'expand segmentBtn' + (metric === i ? ' selected' : '')} tap={() => setMetric(i)} />)}</View>
    <View className="instrument trend">
      <View className="row between">
        <Text className="meterName">{heading}</Text>
        <Text className="meterHint">{duration(selection.seconds)}</Text>
      </View>
      <View className="row between valueRow">
        <Text className="trendValue">{read(selection)}</Text>
        <Text className={'valueFlag ' + severity(selection)}>{state(selection)}</Text>
      </View>
      {values.length ? <View className="plot">
        <Scale ticks={steps} />
        {line !== null && <View className={'referenceLine' + (field === 'kbps' ? ' meanLine' : '')}
          style={{ top: (100 * (top - line) / (top - bottom)) + '%' }} />}
        {critical !== null && <View className="referenceLine criticalLine"
          style={{ top: (100 * (top - critical) / (top - bottom)) + '%' }} />}
        <View className="columns">{slice.map((point, i) => {
          const n = value(point);
          return <View key={i} className={'band sample press ' + severity(point) + (selection === point ? ' focused' : '')}
            aria-label={duration(point.seconds) + '，' + read(point)} onClick={() => select(point)}>
            {gap(i) && <View className="sampleGap" />}
            {n === null ? <Text className="sampleMissing">—</Text> :
              <View className="column" style={{ height: (100 * (n - bottom) / (top - bottom)) + '%' }}>
                <View className="sampleHead" />
              </View>}
          </View>;
        })}</View>
      </View> : <Text className="meterHint">{t("No readings in this range.")}</Text>}
      {!!values.length && <View className="row plotLegend">
        <View className={'legendLine ' + (field === 'kbps' ? 'meanLine' : field === 'lost' ? 'lossKey' : '')} />
        <Text className="meterHint expand">{field === 'kbps' ? t("The dashed line shows the sample mean. Bitrate varies with the audio.") : guide}</Text>
      </View>}
      <View className="row between meterReadout">
        <Button label={t("Older")} variant="windowStep" disabled={end <= windowSize} tap={() => turn(page+1)} />
        <Text className="meterHint">{duration(slice[0].seconds) + ' – ' + duration(slice[slice.length-1].seconds)}</Text>
        <Button label={t("Newer")} variant="windowStep" disabled={!page} tap={() => turn(page-1)} />
      </View>
      {!!values.length && <Text className="meterNote">{t("Bars follow sample order. Tap for elapsed time and value.")}</Text>}
      {!!values.length && slice.some((_,i) => gap(i)) && <Text className="meterNote">{t("A vertical dashed line marks a gap over 310 seconds.")}</Text>}
      {!!values.length && values.length < slice.length && <Text className="meterNote">{t("A dash means a missing reading.")}</Text>}
    </View>
  </View>;
}
