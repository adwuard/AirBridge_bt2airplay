import { t } from '../i18n';
const DP = { command: 101, ack: 102, state: 103, btFirst: 104, spFirst: 108, output: 114 };

export type Dps = Record<string, unknown>;
export interface Kit {
  getDeviceInfo(options: any): void;
  publishDps?(options: any): void;
  publishDpsBase?(options: any): void;
  onDpDataChange(fn: (event: any) => void): void;
  offDpDataChange(fn: (event: any) => void): void;
  onDeviceOnlineStatusUpdate(fn: (event: any) => void): void;
  offDeviceOnlineStatusUpdate(fn: (event: any) => void): void;
}
// The compact, optional DP 103 extension is positional on the wire.
export type Quality = [
  codec: 0 | 1 | 2, inputHz: number, kbps: number, pcmMs: number,
  sent: number, requested: number, resent: number, underruns: number,
  maxLateMs: number, recent: number
];
export type Point = Readonly<{
  seconds: number; kbps: number; buffer: number; rssi: number;
  lost: number; gaps: number; requests: number;
}>;
export type Session = Readonly<{
  id: number; seconds: number; dual: boolean; bands: number[];
  maxUs: number; rounds: number; misses: number; unmatched: number;
  over: number; busy: number; avgKbps: number; minBuffer: number;
  sent: number; lost: number; requests: number; resent: number;
  gaps: number; late: number; codec: number; rate: number;
  ended: boolean; points: Point[]; at: number;
}>;
export interface HistoryStorage { load(): unknown; save(s: string): void; }
export interface DeviceState {
  bt: 'idle' | 'pairing' | 'connected' | 'playing';
  audio: 'idle' | 'connecting' | 'streaming' | 'testing' | 'error';
  auto: boolean;
  rc?: boolean;
  left: string;
  right: string;
  code: number;
  rssi: number;
  lost: number;
  pair: number;
  q?: Quality;
  stats?: Session;
}
export interface Entry { id: string; name: string; connected: boolean; }
export type Command =
  | { op: 'refresh'; quality?: boolean }
  | { op: 'pair' | 'scan' | 'swap' | 'channels' | 'stop' | 'prev' | 'play' | 'pause' | 'next' }
  | { op: 'connect' | 'disconnect' | 'prefer' | 'forget'; id: string }
  | { op: 'auto'; on: boolean }
  | { op: 'history'; page: number }
  | { op: 'route'; left: string; right: string };
export interface Model {
  link: 'loading' | 'missing' | 'online' | 'offline' | 'error';
  state?: DeviceState;
  phones: Entry[];
  speakers: Entry[];
  names: string[];
  scanned: boolean;
  pending: string;
  notice: string;
  error: boolean;
  history: Session[];
  historyPages: number;
  historyPage: number;
  historyLocal: boolean;
}
export function initial(): Model {
  return { link: 'loading', state: undefined, phones: [], speakers: [], names: [], scanned: false,
    pending: '', notice: '', error: false, history: [], historyPages: 0, historyPage: -1, historyLocal: false };
}
const rates = [0, 16000, 32000, 44100, 48000];
const uint = (n: number, max = 0xffffffff) => Number.isSafeInteger(n) && n >= 0 && n <= max;
const goodId = (id: unknown) => typeof id === 'string' && /^[A-F0-9]{12}$/.test(id);
function goodQuality(q: unknown): q is Quality {
  return Array.isArray(q) && q.length === 10 &&
    q.every(n => uint(n)) && q[0] <= 2 && rates.includes(q[1]) && q[9] <= 7;
}
function goodState(x: any): x is DeviceState {
  return x && ['idle','pairing','connected','playing'].includes(x.bt) &&
    ['idle','connecting','streaming','testing','error'].includes(x.audio) &&
    typeof x.auto === 'boolean' && (x.rc === undefined || typeof x.rc === 'boolean') &&
    (x.left === '' || goodId(x.left)) &&
    (x.right === '' || (x.left && goodId(x.right) && x.right !== x.left)) &&
    [x.code,x.rssi,x.lost,x.pair].every(Number.isFinite);
}
const errors: Record<string, string> = {
  get busy() { return t("Device busy. Pause playback and try again."); }, get invalid() { return t("Unknown command. Refresh and try again."); },
  get failed() { return t("Action failed. Check the connection."); }, get offline() { return t("Device offline. Check Wi-Fi."); },
  get not_found() { return t("Device not found. Scan again."); }, get empty() { return t("No devices available."); },
  get unsupported() { return t("Remote unavailable. Use the controls on your phone."); },
};
const received: Record<string, string> = {
  get pair() { return t("Select AirBridge in Bluetooth settings."); },
  get prev() { return t("Previous track requested"); }, get next() { return t("Next track requested"); },
  get play() { return t("Play requested"); }, get pause() { return t("Pause requested"); },
  get channels() { return t("Channel test requested"); }, get stop() { return t("Stop command received"); },
  get route() { return t("Speaker settings received"); }, get swap() { return t("Channel swap received"); },
  get connect() { return t("Connection requested. Check your phone."); }, get disconnect() { return t("Disconnect requested"); },
  get prefer() { return t("Phone priority received"); }, get forget() { return t("Removal request received"); }, get auto() { return t("Reconnect settings received"); },
};
function decode(raw: unknown) {
  if (typeof raw !== 'string') return undefined;
  try { return JSON.parse(raw); } catch { return undefined; }
}

// Both V2 wire records have a 36-byte header. The panel runtime need not
// provide atob or Node's Buffer. Neither size requires base64 padding.
const alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_';
function session(raw: unknown, state?: DeviceState): Session | undefined {
  if (typeof raw !== 'string' || raw.length !== (state ? 48 : 72)) return;
  const bytes: number[] = [];
  for (let i = 0; i < raw.length; i += 4) {
    let word = 0;
    for (let j = 0; j < 4; j++) {
      const digit = alphabet.indexOf(raw[i+j]);
      if (digit < 0) return;
      word = word * 64 + digit;
    }
    bytes.push(word >> 16, (word >> 8) & 255, word & 255);
  }
  const u16 = (i: number) => bytes[i] * 256 + bytes[i+1];
  const u32 = (i: number) => u16(i) * 65536 + u16(i+2);
  const flags = bytes[0], id = u32(1), seconds = bytes[5] * 65536 + u16(6);
  if ((flags & 0xf8) !== 0x20 || !id) return;
  const ended = !!(flags & 4), q = state?.q;
  if (state && (!q || !uint(state.lost) || (!ended && (!Number.isInteger(state.rssi) ||
      state.rssi < -128 || state.rssi > 127)))) return;
  if (!state && (!ended || ![1,2].includes(bytes[52]) || !rates[bytes[53]])) return;
  // Six rounded packet shares, each scaled by 65535. Normalize together to
  // remove rounding drift without rounding away the rarest late packets.
  const weights = flags & 2 ? [24,26,28,30,32,34].map(u16) : [];
  const total = weights.reduce((sum, n) => sum+n, 0);
  const bands = total ? weights.map(n => 100*n/total) : [];
  const lost = state ? state.lost : u32(40), requests = q ? q[5] : u16(44), gaps = q ? q[7] : u16(48);
  return {
    id, seconds, dual: !!(flags & 1), bands, maxUs: u16(8)*10,
    rounds: u16(10), misses: u16(12), unmatched: u16(14), over: u16(16),
    busy: u16(18), avgKbps: u16(20), minBuffer: u16(22) === 65535 ? -1 : u16(22),
    sent: q ? q[4] : u32(36), lost, requests, resent: q ? q[6] : u16(46),
    gaps, late: q ? q[8] : u16(50), codec: q ? q[0] : bytes[52], rate: q ? q[1] : rates[bytes[53]],
    ended, at: ended ? 0 : Date.now(),
    points: state && q && !ended ? [{ seconds, kbps: q[2], buffer: q[3], rssi: state.rssi, lost, gaps, requests }] : [],
  };
}

const maxHistory = 30, maxPoints = 60, perPage = 2, archiveSize = 12;
// A numeric allowlist keeps names, addresses and raw DP payloads out of
// storage. Validate the same shape on restore before it reaches the UI.
function pack(s: Session) {
  return [s.id, s.seconds, +s.dual, s.bands, s.maxUs, s.rounds, s.misses, s.unmatched,
    s.over, s.busy, s.avgKbps, s.minBuffer, s.sent, s.lost, s.requests, s.resent,
    s.gaps, s.late, s.codec, s.rate, +s.ended, s.at,
    s.points.map(p => [p.seconds, p.kbps, p.buffer, p.rssi, p.lost, p.gaps, p.requests])];
}
function unpack(row: unknown): Session | undefined {
  if (!Array.isArray(row) || row.length !== 23) return;
  const [id, seconds, dual, bands, maxUs, rounds, misses, unmatched, over, busy,
    avgKbps, minBuffer, sent, lost, requests, resent, gaps, late, codec, rate, ended, at, data] = row;
  if (!uint(id) || !id || !uint(seconds, 0xffffff) || !uint(dual, 1) || !uint(ended, 1) ||
      !Array.isArray(bands) || ![0,6].includes(bands.length) ||
      !bands.every(n => Number.isFinite(n) && n >= 0 && n <= 100) ||
      (bands.length && Math.abs(bands.reduce((sum,n) => sum+n,0) - 100) > 1e-6) ||
      !uint(maxUs, 655350) || ![rounds, misses, unmatched, over, busy, avgKbps].every(n => uint(n, 65535)) ||
      !(minBuffer === -1 || uint(minBuffer, 65534)) || !uint(codec, 2) || !rates.includes(rate) ||
      ![sent, lost, requests, resent, gaps, late].every(n => uint(n)) ||
      !uint(at, 8640000000000000) || !Array.isArray(data) || data.length > maxPoints) return;
  const points: Point[] = [];
  for (const p of data) {
    if (!Array.isArray(p) || p.length !== 7 || !uint(p[0], seconds) ||
        (points.length && points[points.length-1].seconds > p[0]) ||
        !Number.isInteger(p[3]) || p[3] < -128 || p[3] > 127 ||
        ![p[1],p[2],p[4],p[5],p[6]].every(n => uint(n))) return;
    points.push({ seconds:p[0], kbps:p[1], buffer:p[2], rssi:p[3], lost:p[4], gaps:p[5], requests:p[6] });
  }
  return { id, seconds, dual:!!dual, bands, maxUs, rounds, misses, unmatched, over, busy,
    avgKbps, minBuffer, sent, lost, requests, resent, gaps, late, codec, rate, ended:!!ended, at, points };
}

function readHistory(ack: any, page: number, history: Session[]): Session[] | undefined {
  if (ack.page !== page || !uint(ack.n, archiveSize) || !Array.isArray(ack.h) ||
      ack.h.length !== Math.max(0, Math.min(perPage, ack.n - page*perPage))) return;
  const batch: Session[] = [];
  for (const raw of ack.h) {
    const s = session(raw);
    if (!s || batch.some(t => t.id === s.id)) return;
    const known = history.find(t => t.id === s.id);
    if (known && (known.seconds > s.seconds || known.sent > s.sent)) return;
    batch.push(known ? { ...s, points:known.points, at:known.at } : s);
  }
  const rows = history.filter(t => !batch.some(s => s.id === t.id));
  // The device pages count completed sessions only.
  rows.splice(page*perPage + (rows[0] && !rows[0].ended ? 1 : 0), 0, ...batch);
  return rows.slice(0, maxHistory);
}

function readPages(values: Dps, first: number, count: number): Entry[] {
  const rows: Entry[] = [];
  const phones = first === DP.btFirst;
  for (let i = 0; i < count; i++) {
    const page = decode(values[first + i]);
    if (!Array.isArray(page) || page.length > 2) continue;
    for (const row of page) {
      if (!Array.isArray(row) || !goodId(row[0]) || typeof row[1] !== 'string' ||
          (phones && typeof row[2] !== 'boolean') || rows.some(r => r.id === row[0])) continue;
      rows.push({ id: row[0], name: row[1].trim() || (phones ? t("Unnamed phone") : t("Unnamed speaker")),
        connected: phones && row[2] });
    }
  }
  return rows;
}

export class Bridge {
  private model = initial();
  private pages: Dps = {};
  private requestedPage = -1;
  private active = false;
  private query = '';
  private epoch = 0;
  private timeout?: ReturnType<typeof setTimeout>;
  constructor(private kit: Kit, private id: string, private render: (m: Model) => void,
              private storage?: HistoryStorage) {
    if (!id || !storage) return;
    try {
      const data = decode(storage.load());
      this.model.historyLocal = true;
      if (!Array.isArray(data) || data[0] !== 2 || data.length > maxHistory+1) return;
      const history: Session[] = [];
      for (const row of data.slice(1)) {
        const s = unpack(row);
        if (!s || (history.length && !s.ended) || history.some(t => t.id === s.id)) return;
        history.push(s);
      }
      this.model.history = history;
    } catch { this.model.historyLocal = false; }
  }
  private update(patch: Partial<Model>) {
    if (patch.history?.length && patch.history !== this.model.history && this.storage && this.id) {
      try {
        this.storage.save(JSON.stringify([2, ...patch.history.map(pack)]));
        patch.historyLocal = true;
      } catch { patch.historyLocal = false; }
    }
    this.model = { ...this.model, ...patch };
    this.render(this.model);
  }
  private reset(link: Model['link']) {
    const { history, historyLocal } = this.model;
    this.update({ ...initial(), link, history, historyLocal });
  }
  clearHistory() {
    const patch: Partial<Model> = {};
    if (this.model.pending === 'history') {
      this.clear();
      patch.pending = '';
    }
    if (this.id && this.storage) {
      try {
        this.storage.save('[]');
        patch.historyLocal = true;
      } catch {
        // Leave the rows visible so the user can retry the deletion.
        this.update({ ...patch, historyLocal:false, error:true, notice:t("Could not clear local history. Try again.") });
        return;
      }
    }
    const state = this.model.state;
    if (state?.stats) patch.state = { ...state, stats: { ...state.stats, at:0, points:[] } };
    this.update({ ...patch, history:[], historyPages:0, historyPage:-1, error:false, notice:'' });
  }
  private observe(state: DeviceState, raw: unknown, patch: Partial<Model>) {
    const history = this.model.history, current = history[0];
    // The only trusted source of stats is the versioned binary extension.
    delete state.stats;
    patch.state = state;
    const next = state.audio === 'testing' ? undefined : session(raw, state);
    if (!next || (!next.ended && state.audio !== 'streaming')) {
      if (state.audio !== 'streaming' && current && !current.ended) {
        patch.history = [{ ...current, ended:true }, ...history.slice(1)];
      }
      return;
    }
    const old = history.find(s => s.id === next.id);
    // A delayed live report cannot revive a completed session. A delayed
    // final summary may still fill in its row without replacing live status.
    if (old && ((!next.ended && old.ended) || old.seconds > next.seconds ||
        old.sent > next.sent || old.lost > next.lost)) {
      if (this.model.state) patch.state = this.model.state;
      return;
    }
    const otherActive = current && !current.ended && current.id !== next.id;
    if (next.ended && (otherActive || (old && old !== current)) && this.model.state) {
      patch.state = this.model.state;
    }
    const sameSample = old && old.seconds === next.seconds && old.sent === next.sent &&
      old.lost === next.lost && old.gaps === next.gaps && old.requests === next.requests;
    const points = next.ended || sameSample ? old?.points || [] :
      [...(old?.points || []), ...next.points].slice(-maxPoints);
    // Each histogram already covers the entire session. Final reports and
    // manual refreshes of the same observation do not add trend samples.
    const row = { ...next, points, at:old?.at || next.at };
    if (!next.ended) state.stats = row;
    if (old) {
      if (JSON.stringify(pack(old)) !== JSON.stringify(pack(row))) {
        patch.history = history.map(s => s.id === row.id ? row : s);
      }
    } else if (next.ended && otherActive) {
      patch.history = [current, row, ...history.slice(1, maxHistory-1)];
    } else {
      const rest = history.slice(0, maxHistory-1);
      if (otherActive) rest[0] = { ...current, ended:true };
      patch.history = [row, ...rest];
    }
  }
  private clear() {
    this.query = '';
    clearTimeout(this.timeout);
  }
  private fail(text: string) {
    this.clear();
    this.update({ error: true, notice: text, pending: '' });
  }
  private dps = (event: { deviceId: string; dps: Dps }) => {
    if (!this.active || this.model.link !== 'online' || event?.deviceId !== this.id ||
        !event.dps || typeof event.dps !== 'object') return;
    const data = event.dps;
    const patch: Partial<Model> = {};
    for (let key = DP.btFirst; key < DP.output; key++) {
      if (data[key] !== undefined) this.pages[key] = data[key];
    }
    patch.phones = readPages(this.pages, DP.btFirst, 4);
    patch.speakers = readPages(this.pages, DP.spFirst, 6);
    if (DP.state in data) {
      const value = decode(data[DP.state]);
      const raw = value?.x;
      if (goodState(value)) {
        // A missing or malformed quality report must clear old measurements
        // without breaking playback controls on older firmware.
        if (!goodQuality(value.q)) delete value.q;
        this.observe(value, raw, patch);
      }
      else { patch.state = undefined; patch.error = true; patch.notice = t("Unexpected status. Check firmware and product data points."); }
    }
    if (DP.output in data) {
      const names = decode(data[DP.output]);
      patch.names = Array.isArray(names) && names.length === 2 && names.every(v => typeof v === 'string') ? names : [];
    }
    const ack = decode(data[DP.ack]);
    if (this.query && ack && ack.q === this.query) {
      this.clear();
      const op = this.model.pending;
      patch.pending = '';
      if (op === 'scan') patch.scanned = ack.result === 'ok' || ack.result === 'empty';
      if (op === 'history' && ack.result === 'ok') {
        const history = readHistory(ack, this.requestedPage, patch.history || this.model.history);
        if (history) {
          patch.history = history;
          patch.historyPage = ack.page;
          patch.historyPages = Math.ceil(ack.n / perPage);
        } else {
          patch.error = true;
          patch.notice = t("Invalid session data. Sync again.");
        }
      }
      if (!patch.error) {
        patch.error = ack.result !== 'ok';
        const error = Object.prototype.hasOwnProperty.call(errors, ack.result) && errors[ack.result];
        patch.notice = patch.error ? (error || t("The device could not complete this action.")) : (received[op] || '');
      }
    }
    this.update(patch);
  };
  private online = (event: { deviceId: string; online: boolean }) => {
    if (!this.active || event?.deviceId !== this.id || typeof event.online !== 'boolean') return;
    const link = event.online ? 'online' : 'offline';
    if (this.model.link === link) return;
    ++this.epoch;
    this.clear();
    this.pages = {};
    this.reset(link);
    if (event.online) this.send({ op: 'refresh' });
  };
  start() {
    if (!this.id) {
      this.update({ link: 'missing', error: true, notice: t("Open the linked AirBridge device in Tuya Smart to continue.") });
      return;
    }
    if (this.active) this.close();
    this.active = true;
    this.reset('loading');
    const epoch = ++this.epoch;
    const fail = () => {
      if (this.active && this.epoch === epoch) {
        clearTimeout(this.timeout);
        this.update({ link: 'error', error: true, notice: t("Check account access and network connectivity.") });
      }
    };
    try {
      this.timeout = setTimeout(fail, 10000);
      this.kit.onDpDataChange(this.dps);
      this.kit.onDeviceOnlineStatusUpdate(this.online);
      this.kit.getDeviceInfo({ deviceId: this.id, fail, success: (info: any) => {
        if (!this.active || this.epoch !== epoch) return;
        if (!info || typeof info.isOnline !== 'boolean' || (info.deviceId && info.deviceId !== this.id)) return fail();
        // The cloud snapshot may be old. Only render fresh reports after refresh.
        this.online({ deviceId: this.id, online: info.isOnline });
      } });
    } catch { fail(); }
  }
  close() {
    this.active = false;
    ++this.epoch;
    this.clear();
    if (this.id) {
      this.kit?.offDpDataChange?.(this.dps);
      this.kit?.offDeviceOnlineStatusUpdate?.(this.online);
    }
  }
  send(command: Command) {
    const m = this.model;
    if (!this.active || m.link !== 'online' || this.query ||
        (!m.state && command.op !== 'refresh' && command.op !== 'history')) return;
    if (command.op === 'history') {
      if (!uint(command.page, archiveSize / perPage - 1)) return this.fail(t("Select a valid history page."));
      this.requestedPage = command.page;
    }
    if (['prev','play','pause','next'].includes(command.op)) {
      if (!m.state?.rc || !['connected','playing'].includes(m.state.bt)) return this.fail(errors.unsupported);
      if (m.state.audio === 'testing') return this.fail(errors.busy);
    }
    if ('id' in command && !m.phones.some(p => p.id === command.id)) return this.fail(t("The phone list changed. Select again."));
    if (command.op === 'route') {
      const known = (id: string) => m.speakers.some(s => s.id === id);
      if (!m.scanned || !known(command.left) || (command.right && !known(command.right)) ||
          command.left === command.right) return this.fail(t("Choose two different speakers from the results."));
    }
    if (command.op === 'pair' && (m.phones.some(p => p.connected) || m.state!.bt === 'connected' || m.state!.bt === 'playing'))
      return this.fail(t("Disconnect the current phone first."));
    if (command.op === 'scan') {
      for (let i = 0; i < 6; i++) delete this.pages[DP.spFirst+i];
      this.update({ scanned: false, speakers: [] });
    }
    const q = ('00000000' + Math.floor(Math.random() * 4294967296).toString(16)).slice(-8);
    this.query = q;
    this.update({ pending: command.op, notice: '', error: false });
    this.timeout = setTimeout(() => {
      if (this.query === q) this.fail(t("No acknowledgment yet. Refresh and try again."));
    }, command.op === 'scan' ? 20000 : 12000);
    const fail = () => { if (this.query === q) this.fail(t("Could not send the command. Check that AirBridge is online.")); };
    try {
      const publish = this.kit.publishDps || this.kit.publishDpsBase;
      if (!publish) return fail();
      publish.call(this.kit, { deviceId: this.id, mode: 2, pipelines: [0,1], options: {},
        dps: { [DP.command]: JSON.stringify({ q, ...command }) },
        success: (ok: boolean) => { if (ok === false) fail(); }, fail });
    } catch { fail(); }
  }
}
