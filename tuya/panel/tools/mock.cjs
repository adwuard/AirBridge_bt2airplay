// Offline preview only. Deliberately outside src/ and never loaded in the Ray bundle.
module.exports = function demo(schedule = setTimeout, automatic = false, english = false) {
  const deviceId = 'airbridge-offline-demo';
  const speakers = [['0A0000000001', (english ? 'Window' : '客厅窗边')], ['0A0000000002', (english ? 'Bookshelf' : '客厅书架')], ['0A0000000003', (english ? 'Bedroom' : '卧室音箱')]];
  const phones = [['0B0000000001', (english ? 'My iPhone' : '我的 iPhone'), true], ['0B0000000002', (english ? 'Work phone' : '工作手机'), false]];
  const state = { bt: 'connected', audio: 'idle', auto: true, left: speakers[0][0],
    right: speakers[1][0], code: 0, rssi: -52, lost: 0, pair: 0 };
  let online = true, scanned = false, failNext = false, sequence = 2;
  let notify, status, live, timer, sessionId = 100;
  const storage = new Map();

  // DP 103.x is a 36-byte QoS snapshot. DP 102.h entries append 18 bytes
  // of final counters. Both encode whole triples as unpadded base64url.
  function encode(s, ended, history = false) {
    const bytes = [];
    function put(n, size = 2) {
      for (let shift = (size-1)*8; shift >= 0; shift -= 8) bytes.push((n >>> shift) & 255);
    }
    put(0x22 | +s.dual | (ended ? 4 : 0), 1);
    put(s.id, 4);
    put(s.seconds, 3);
    for (const n of [s.maxUs/10, s.dual ? s.seconds : 0, s.misses, s.unmatched,
      s.over, s.busy, Math.round(s.kbpsSum/s.seconds), s.minBuffer]) put(Math.min(65535, n));
    for (const n of s.histogram) put(Math.round(n*65535/s.q[4]));
    if (history) {
      put(s.q[4], 4);
      put(s.lost, 4);
      for (const n of s.q.slice(5, 9)) put(Math.min(65535, n));
      put(s.q[0], 1);
      put(s.q[1] === 48000 ? 4 : 3, 1);
    }
    const alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_';
    let out = '';
    for (let i = 0; i < bytes.length; i += 3) {
      const n = bytes[i]*65536 + bytes[i+1]*256 + bytes[i+2];
      for (let shift = 18; shift >= 0; shift -= 6) out += alphabet[(n >>> shift) & 63];
    }
    return out;
  }
  function session(id, dual) {
    return { id, dual, count:0, seconds:14, lost:0, busy:0, minBuffer:65535,
      maxUs:dual ? 450 : 0, misses:0, unmatched:0, over:0, kbpsSum:0,
      histogram:Array(6).fill(0),
      q:[dual ? 2 : 1,48000,1376,1184,dual ? 3520 : 1760,6,5,0,9,0] };
  }
  function sample(s, flags = 0, elapsed = 300) {
    const i = s.count++, q = s.q;
    const lost = flags & 1 ? 23 : 0;
    const sent = i ? Math.round(elapsed*44100/352)*(s.dual ? 2 : 1) - lost : q[4];
    if (i) {
      s.seconds += elapsed;
      q[4] += sent;
    }
    q[2] = s.dual ? Math.round(1376 + 184*Math.sin(i*0.8) - 125*Math.sin(i*1.9)) : 1411;
    q[3] = flags & 2 ? 125 : Math.round(1184 + 37*Math.sin(i*1.5));
    q[9] = flags;
    s.rssi = Math.round(-52 - 6*Math.sin(i*0.6) - (flags & 1 ? 17 : 0));
    if (flags & 1) {
      s.lost += lost;
      s.busy += 128;
      q[8] = 116;
      if (s.dual) { s.unmatched++; s.over += 4; s.maxUs = 23810; s.misses++; }
    }
    if (flags & 2) q[7]++;
    if (flags & 4) { q[5] += 9; q[6] += 8; }
    s.kbpsSum += q[2] * (i ? elapsed : 14);
    s.minBuffer = Math.min(s.minBuffer, q[3]);
    // Successful original packets only. Bucket edges in ms: 0,2,4,8,16,32.
    const tail = lost ? [.13,.07,.008,.003,.001] : [.08,.02,i%4 ? 0 : .001,0,0];
    let fast = sent;
    for (let j = 0; j < tail.length; j++) {
      const n = Math.round(tail[j]*sent);
      s.histogram[j+1] += n;
      fast -= n;
    }
    s.histogram[0] += fast;
  }
  const records = [11,32,19,1,7].map((samples, i) => {
    const s = session(sessionId-i, i%2 === 0);
    for (let j = 0; j < samples; j++) sample(s, j === 3 ? [0,2,5,0,4][i] : 0);
    return encode(s, true, true);
  });
  function play(flags = 0, elapsed = 300) {
    if (!live) live = session(++sessionId, !!state.right);
    state.bt = 'playing';
    state.audio = 'streaming';
    sample(live, flags, elapsed);
    live.sampledAt = Date.now();
    if (automatic) {
      clearTimeout(timer);
      timer = schedule(() => simulation.tick(), 300000);
    }
  }
  const report = ack => {
    const snapshot = live;
    const ended = !!live && state.audio !== 'streaming';
    if (ended) {
      if (automatic) clearTimeout(timer);
      records.unshift(encode(live, true, true));
      if (records.length > 12) records.pop();
      live = undefined;
    }
    if (!online || !notify) return;
    const name = id => speakers.find(s => s[0] === id)?.[1] || '';
    const rc = state.bt === 'playing' || state.bt === 'connected';
    const dual = !!state.right;
    const q = snapshot ? snapshot.q
      : state.audio === 'testing' ? [1,0,dual ? 2822 : 1411,0,dual ? 620 : 310,0,0,0,2,0]
      : [0,0,0,0,0,0,0,0,0,0];
    const data = { ...state, rc, q };
    if (snapshot) {
      Object.assign(data, { x:encode(snapshot, ended), lost:snapshot.lost, rssi:snapshot.rssi });
      // This DP contains ASCII only. Match the firmware's optional extension.
      if (JSON.stringify(data).length > 255) delete data.x;
    }
    const dps = { 103: JSON.stringify(data), 114: JSON.stringify([name(state.left), name(state.right)]) };
    if (ack) dps[102] = JSON.stringify(ack);
    for (let i = 0; i < 4; i++) dps[104 + i] = JSON.stringify(phones.slice(i*2, i*2 + 2));
    for (let i = 0; i < 6; i++) dps[108 + i] = scanned ? JSON.stringify(speakers.slice(i*2, i*2 + 2)) : '[]';
    notify({ deviceId, dps });
  };
  const pair = () => {
    if (state.bt !== 'pairing') return;
    state.pair = 0;
    state.bt = 'connected';
    sequence++;
    phones.push(['0B000000000' + sequence.toString(16).toUpperCase(), (english ? 'New phone ' : '新手机 ') + sequence, true]);
    report();
  };
  const simulation = {
    disconnect: () => { online = !online; status?.({ deviceId, online }); return online; },
    fail: () => { failNext = true; },
    play: (flags = 0) => {
      if (!online || !state.left || state.audio === 'testing' || !phones.some(p => p[2])) return false;
      play(flags);
      report();
      return true;
    },
    tick: (flags = 0) => online && !!live && simulation.play(flags),
    trend: () => {
      if (!simulation.play()) return false;
      for (let i = 1; i < 24; i++) simulation.tick(i === 5 ? 4 : i === 15 ? 1 : i === 19 ? 2 : 0);
      return true;
    },
  };
  const device = {
    onDpDataChange(cb) { notify = cb; },
    offDpDataChange(cb) { if (notify === cb) notify = undefined; },
    onDeviceOnlineStatusUpdate(cb) { status = cb; },
    offDeviceOnlineStatusUpdate(cb) { if (status === cb) status = undefined; },
    getDeviceInfo({ success }) { success({ deviceId, isOnline: online }); },
    publishDpsBase({ dps, success, fail }) {
      if (!online) return fail();
      const c = JSON.parse(dps[101]);
      success(true);
      schedule(() => {
        if (failNext) { failNext = false; return report({ q: c.q, result: 'failed' }); }
        const i = phones.findIndex(p => p[0] === c.id);
        if (c.id && i < 0) return report({ q: c.q, result: 'not_found' });
        switch (c.op) {
          case 'play': play(); break;
          case 'history': {
            const page = c.page;
            if (!Number.isInteger(page) || page < 0 || page > 5)
              return report({ q:c.q, result:'invalid' });
            return report({ q:c.q, result:'ok', page, n:records.length,
              h:records.slice(page*2, page*2+2) });
          }
          case 'pause': state.bt = 'connected'; state.audio = 'idle'; break;
          case 'prev': case 'next': break;
          case 'pair':
            if (phones.length === 8) return report({ q: c.q, result: 'busy' });
            state.bt = 'pairing'; state.pair = 120;
            schedule(pair, 3000); break;
          case 'connect': phones.forEach(p => { p[2] = p[0] === c.id; }); state.bt = 'connected'; break;
          case 'disconnect': phones[i][2] = false; state.bt = 'idle'; state.audio = 'idle'; break;
          case 'prefer': phones.unshift(...phones.splice(i, 1)); break;
          case 'forget': if (phones[i][2]) { state.bt = 'idle'; state.audio = 'idle'; } phones.splice(i, 1); break;
          case 'auto': state.auto = c.on; break;
          case 'scan': scanned = true; break;
          case 'route': state.left = c.left; state.right = c.right; break;
          case 'swap': [state.right, state.left] = [state.left, state.right]; break;
          case 'channels': state.audio = 'testing';
            schedule(() => { if (state.audio === 'testing') { state.audio = 'idle'; report(); } }, 6000); break;
          case 'stop': state.audio = 'idle'; break;
          case 'refresh':
            if (live) play(0, Math.max(1, Math.floor((Date.now()-live.sampledAt)/1000)));
            break;
          default: return report({ q: c.q, result: 'invalid' });
        }
        report({ q: c.q, result: 'ok' });
      }, c.op === 'scan' ? 900 : 300);
    },
  };
  return { simulation, device, View: 'div', Text: 'span', Image: 'img',
    getStorageSync: ({ key }) => storage.get(key),
    setStorageSync: ({ key, data }) => { storage.set(key, data); return null; },
    getLaunchOptionsSync: () => ({ query: { deviceId } }),
    showModal: ({ title, content, success }) => success({ confirm: window.confirm(title + '\n' + content) }),
  };
};
