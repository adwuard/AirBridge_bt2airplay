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
}
export interface Entry { id: string; name: string; connected: boolean; }
export type Command =
  | { op: 'refresh' | 'pair' | 'scan' | 'swap' | 'channels' | 'stop' | 'prev' | 'play' | 'pause' | 'next' }
  | { op: 'connect' | 'disconnect' | 'prefer' | 'forget'; id: string }
  | { op: 'auto'; on: boolean }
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
}
export function initial(): Model {
  return { link: 'loading', state: undefined, phones: [], speakers: [], names: [], scanned: false,
    pending: '', notice: '', error: false };
}
const goodId = (id: unknown) => typeof id === 'string' && /^[A-F0-9]{12}$/.test(id);
function goodState(x: any): x is DeviceState {
  return x && ['idle','pairing','connected','playing'].includes(x.bt) &&
    ['idle','connecting','streaming','testing','error'].includes(x.audio) &&
    typeof x.auto === 'boolean' && (x.rc === undefined || typeof x.rc === 'boolean') &&
    (x.left === '' || goodId(x.left)) &&
    (x.right === '' || (x.left && goodId(x.right) && x.right !== x.left)) &&
    [x.code,x.rssi,x.lost,x.pair].every(Number.isFinite);
}
const errors: Record<string, string> = {
  busy: '设备正忙，请暂停播放后重试', invalid: '设备无法识别这项操作，请刷新后重试',
  failed: '操作失败，请检查设备连接', offline: '设备离线，请检查网络',
  not_found: '未找到目标设备，请重新搜索', empty: '没有找到可用设备',
  unsupported: '手机遥控尚未就绪，请在手机播放器上操作',
};
const received: Record<string, string> = {
  pair: '请到手机蓝牙设置中选择 AirBridge',
  prev: '已发送上一首', next: '已发送下一首',
  play: '已发送播放指令', pause: '已发送暂停指令',
  channels: '已请求播放左右声道提示', stop: '设备已收到停止指令',
  route: '设备已收到音箱设置', swap: '设备已收到互换指令',
  connect: '正在请求手机连接，请留意手机提示', disconnect: '已请求断开连接',
  prefer: '设备已收到优先顺序设置', forget: '设备已收到移除指令', auto: '设备已收到回连设置',
};
function decode(raw: unknown) {
  if (typeof raw !== 'string') return undefined;
  try { return JSON.parse(raw); } catch { return undefined; }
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
      rows.push({ id: row[0], name: row[1].trim() || (phones ? '未命名手机' : '未命名音箱'),
        connected: phones && row[2] });
    }
  }
  return rows;
}

export class Bridge {
  private model = initial();
  private pages: Dps = {};
  private active = false;
  private query = '';
  private epoch = 0;
  private timeout?: ReturnType<typeof setTimeout>;
  constructor(private kit: Kit, private id: string, private render: (m: Model) => void) {}
  private update(patch: Partial<Model>) {
    this.model = { ...this.model, ...patch };
    this.render(this.model);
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
      if (goodState(value)) patch.state = value;
      else { patch.state = undefined; patch.error = true; patch.notice = '状态格式异常，请检查固件与产品功能点'; }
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
      if (!patch.error) {
        patch.error = ack.result !== 'ok';
        const error = Object.prototype.hasOwnProperty.call(errors, ack.result) && errors[ack.result];
        patch.notice = patch.error ? (error || '设备未能完成操作') : (received[op] || '');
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
    this.update({ ...initial(), link });
    if (event.online) this.send({ op: 'refresh' });
  };
  start() {
    if (!this.id) {
      this.update({ link: 'missing', error: true, notice: '请从涂鸦智能 App 中打开已绑定的 AirBridge 设备。' });
      return;
    }
    if (this.active) this.close();
    this.active = true;
    this.update(initial());
    const epoch = ++this.epoch;
    const fail = () => {
      if (this.active && this.epoch === epoch) {
        clearTimeout(this.timeout);
        this.update({ link: 'error', error: true, notice: '无法读取设备，请检查账号权限和网络。' });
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
    if (!this.active || m.link !== 'online' || this.query || (!m.state && command.op !== 'refresh')) return;
    if (['prev','play','pause','next'].includes(command.op)) {
      if (!m.state?.rc || !['connected','playing'].includes(m.state.bt)) return this.fail(errors.unsupported);
      if (m.state.audio === 'testing') return this.fail(errors.busy);
    }
    if ('id' in command && !m.phones.some(p => p.id === command.id)) return this.fail('手机列表已更新，请重新选择');
    if (command.op === 'route') {
      const known = (id: string) => m.speakers.some(s => s.id === id);
      if (!m.scanned || !known(command.left) || (command.right && !known(command.right)) ||
          command.left === command.right) return this.fail('请从搜索结果中选择不同的音箱');
    }
    if (command.op === 'pair' && (m.phones.some(p => p.connected) || m.state!.bt === 'connected' || m.state!.bt === 'playing'))
      return this.fail('请先断开当前手机');
    if (command.op === 'scan') {
      for (let i = 0; i < 6; i++) delete this.pages[DP.spFirst+i];
      this.update({ scanned: false, speakers: [] });
    }
    const q = ('00000000' + Math.floor(Math.random() * 4294967296).toString(16)).slice(-8);
    this.query = q;
    this.update({ pending: command.op, notice: '', error: false });
    this.timeout = setTimeout(() => {
      if (this.query === q) this.fail('还没有收到设备确认，请刷新状态后再试');
    }, command.op === 'scan' ? 20000 : 12000);
    const fail = () => { if (this.query === q) this.fail('指令发送失败，请检查设备是否在线'); };
    try {
      const publish = this.kit.publishDps || this.kit.publishDpsBase;
      if (!publish) return fail();
      publish.call(this.kit, { deviceId: this.id, mode: 2, pipelines: [0,1], options: {},
        dps: { [DP.command]: JSON.stringify({ q, ...command }) },
        success: (ok: boolean) => { if (ok === false) fail(); }, fail });
    } catch { fail(); }
  }
}
