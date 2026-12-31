// Offline preview only. Deliberately outside src/ and never loaded in the Ray bundle.
module.exports = function demo(schedule = setTimeout) {
  const deviceId = 'airbridge-offline-demo';
  const speakers = [['0A0000000001', '客厅窗边'], ['0A0000000002', '客厅书架'], ['0A0000000003', '卧室音箱']];
  const phones = [['0B0000000001', '我的 iPhone', true], ['0B0000000002', '工作手机', false]];
  const state = { bt: 'connected', audio: 'idle', auto: true, left: speakers[0][0],
    right: speakers[1][0], code: 0, rssi: -52, lost: 0, pair: 0 };
  let online = true, scanned = false, failNext = false, sequence = 2;
  let notify, status;
  const report = ack => {
    if (!online || !notify) return;
    const name = id => speakers.find(s => s[0] === id)?.[1] || '';
    const rc = state.bt === 'playing' || state.bt === 'connected';
    const dps = { 103: JSON.stringify({ ...state, rc }), 114: JSON.stringify([name(state.left), name(state.right)]) };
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
    phones.push(['0B000000000' + sequence.toString(16).toUpperCase(), '新手机 ' + sequence, true]);
    report();
  };
  const simulation = {
    disconnect: () => { online = !online; status?.({ deviceId, online }); return online; },
    fail: () => { failNext = true; },
    play: () => {
      if (!online || !state.left || state.audio === 'testing' || !phones.some(p => p[2])) return false;
      state.bt = 'playing'; state.audio = 'streaming'; report();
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
          case 'play': state.bt = 'playing'; state.audio = 'streaming'; break;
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
          case 'refresh': break;
          default: return report({ q: c.q, result: 'invalid' });
        }
        report({ q: c.q, result: 'ok' });
      }, c.op === 'scan' ? 900 : 300);
    },
  };
  return { simulation, device, View: 'div', Text: 'span', Image: 'img',
    getLaunchOptionsSync: () => ({ query: { deviceId } }),
    showModal: ({ title, content, success }) => success({ confirm: window.confirm(title + '\n' + content) }),
  };
};
