#!/usr/bin/env python3
"""Generate the self-contained AB-04 preview. Requires Python 3 and a C11 compiler."""
import argparse
import base64
import io
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

# Exercise the production code on synthetic inputs only. Each F record has a
# text header followed by 1024 raw bytes in SSD1306 page order, with no padding.
HOST = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "controls.h"
#include "status_led.h"
#include "buffer.h"

static ui_state states[64];
static unsigned count = 1;
static unsigned intern(ui_state u) {
    if (u.view != LIST && u.view != VERIFY) u.item = 0;
    for (unsigned i=0; i<count; i++) {
        ui_state s = states[i];
        if (s.page==u.page && s.view==u.view && s.item==u.item &&
            s.accept==u.accept && s.verify_until==u.verify_until) return i;
    }
    assert(count < sizeof states/sizeof *states);
    states[count] = u;
    return count++;
}

static enum key_event press(int duration, bool after_tap, bool immediate) {
    key_state key = {.immediate=immediate};
    int start=after_tap?200:0;
    for (int t=0; t<start+duration+DOUBLE_MS+100; t+=20) {
        bool down = t<100 || (t>=start && t<start+duration);
        enum key_event k = key_update(&key,down,t);
        if (k!=NONE) return k;
    }
    return NONE;
}

static void transitions(void) {
    enum key_event inputs[] = {press(100,false,false),press(100,true,false),press(HOLD_MS,false,false),
                              press(BACK_MS,false,false),press(ARM_MS,false,false),NONE};
    const char *actions[] = {[UI_NONE]="-",[UI_PAIR]="pair",[UI_TEST]="test",
                             [UI_REBOOT]="reboot",[UI_RESET]="reset"};
    assert(inputs[0]==TAP && inputs[1]==DOUBLE_TAP && inputs[2]==CONFIRM &&
           inputs[3]==BACK && inputs[4]==EXTENDED);
    assert(press(HOLD_MS,true,false)==TAP && press(100,true,true)==TAP);
    printf("T %u %u %u %u\n",HOLD_MS,BACK_MS,ARM_MS,DOUBLE_MS);
    for (unsigned i=0; i<count; i++) {
        ui_state s = states[i];
        printf("S %d %d %u %u %d",s.page,s.view,s.item,s.accept,(int)s.verify_until);
        for (unsigned e=0; e<sizeof inputs/sizeof *inputs; e++) {
            ui_state next=s;
            enum ui_action a=ui_update(&next,inputs[e],true,inputs[e]==NONE?s.verify_until:0);
            printf(" %u %s",intern(next),actions[a]);
        }
        putchar('\n');
    }
}

static void frame(const char *tag, screen_info v) {
    uint8_t bytes[1024];
    screen_render(&v,bytes);
    printf("F %s\n",tag);
    fwrite(bytes,1,sizeof bytes,stdout);
}

static void light(const char *tag, light_state l) {
    printf("L %s",tag);
    for (int t=0; t<16000; t+=20) printf(" %u",(unsigned)light_color(l,t));
    putchar('\n');
}

static void scene(const char *tag, bool wifi, bool phone, bool dual, int rssi,
                  unsigned kbps, unsigned buffer, unsigned lost, unsigned gaps, unsigned ask) {
    bool setup=!strcmp(tag,"setup"), pair=!strcmp(tag,"pair");
    bool stream=kbps!=0;
    screen_info v={.setup=setup, .online=wifi, .paired=phone, .live=stream && phone,
        .sending=stream, .dual=dual, .pairing_s=pair?120:0, .rate=phone && stream && strcmp(tag,"demoBT")?44100:0,
        .channel=wifi?6:0, .level=23600, .target_ms=TARGET_MS, .phones=2, .rssi=rssi,
        .name=setup?"AB04":"AirBridge", .ip="192.0.2.1", .speaker=dual?"客厅左":"客厅",
        .right=dual?"客厅右":NULL, .phone="Demo Phone", .id="DEMO", .version="0.0-DEMO"};
    audio_quality q={.delay={2620,340,135,60,40,5},
        .codec=stream?(dual?2:1):0, .rate=v.rate, .buffer_ms=buffer,
        .sent=stream?10000-lost:0, .lost=lost, .gaps=gaps, .requests=ask, .resent=ask,
        .pairs=stream && dual?5000-lost:0, .pair_max_us=stream && dual?(lost?27200:ask?2700:440):0,
        .late_ms=stream?(lost?72:4):0, .session=1};
    if (!stream) memset(q.delay,0,sizeof q.delay);
    qos_meter meter={0};
    qos_update(&meter,q,0,stream,0);
    qos_update(&meter,q,kbps*125,stream,1000);
    v.q=meter.value;
    printf("M %s %d %d %d %d %d\n",tag,wifi,phone,stream,pair,setup);
    light(tag,(light_state){.setup=setup, .wifi=wifi, .phone=phone, .streaming=stream,
                           .pairing=pair, .alerts=v.q.flags});
    for (unsigned i=0; i<count; i++) {
        v.ui=states[i];
        frame(tag,v);
    }
    v.ui=states[0];
    if (stream || pair) {
        char tag2[32];
        snprintf(tag2,sizeof tag2,"%sMotion",tag);
        for (int j=0; j<(pair?120:16); j++) {
            v.now=pair?j*1000:j*115;
            if (pair) v.pairing_s=120-j;
            frame(tag2,v);
        }
    }
}

int main(void) {
    transitions();
    //              WiFi BT  L/R RSSI  kbps  ms  lost gap ask
    scene("live",     1, 1, 1, -51, 1152, 1192,  0, 0,  0);
    scene("single",   1, 1, 0, -54, 1411, 1184,  0, 0,  0);
    scene("loss",     1, 1, 1, -79,  972,  910, 47, 0, 24);
    scene("gap",      1, 1, 1, -61,  826,  132,  0, 3,  0);
    scene("retx",     1, 1, 1, -68, 1145, 1120,  0, 0, 18);
    scene("linked",   1, 1, 1, -54,    0,    0,  0, 0,  0);
    scene("idle",     1, 0, 1, -54,    0,    0,  0, 0,  0);
    scene("pair",     1, 0, 1, -54,    0,    0,  0, 0,  0);
    scene("offline",  0, 0, 1,   0,    0,    0,  0, 0,  0);
    scene("setup",    0, 0, 0,   0,    0,    0,  0, 0,  0);
    scene("demo",     1, 0, 1, -54,  672,    0,  0, 0,  0);
    scene("demoBT",   1, 1, 1, -54,  672,    0,  0, 0,  0);
    light("hold",(light_state){.held_ms=HOLD_MS});
    light("back",(light_state){.held_ms=BACK_MS});
    light("extended",(light_state){.held_ms=ARM_MS});
    light("armed",(light_state){.armed=true});
    screen_info v={0};
    for (int ms=0; ms<=BACK_MS; ms+=20) {
        v.held_ms=ms;
        frame("hold",v);
    }
    v.held_ms=0;
    v.ui.notice_until=1800;
    v.ui.notice=BUSY; frame("busy",v);
    v.ui.notice=UNPLUG_PHONE; frame("unplug",v);
    v.ui.notice=NO_TARGET; frame("target",v);
    return ferror(stdout);
}
"""


def capture():
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / 'console'
        src = ROOT / 'main'
        subprocess.run(['cc', '-std=c11', '-DAIRBRIDGE_TUYA', '-Wall', '-Wextra', '-Werror',
                        '-I', str(src), str(src/'controls.c'), '-x', 'c', '-', '-o', str(exe)],
                       input=HOST, text=True, check=True)
        records = io.BytesIO(subprocess.check_output([str(exe)]))
    data = dict(states=[], frames={}, lights={}, modes={})
    unique = {}
    for line in records:
        kind, tag, *fields = line.decode('ascii').split()
        if kind == 'T':
            data['timing'] = list(map(int, [tag, *fields]))
        elif kind == 'S':
            page, view, item, accept, timeout = map(int, [tag, *fields[:4]])
            edges = [[int(i), a] for i, a in zip(fields[4::2], fields[5::2])]
            data['states'].append(dict(page=page, view=view, item=item, accept=accept,
                                       timeout=timeout, edges=edges))
        elif kind == 'M':
            data['modes'][tag] = dict(zip(('wifi','phone','stream','pair','setup'),map(int,fields)))
        elif kind == 'L':
            seq = list(map(int, fields))
            n = len(seq)
            data['lights'][tag] = next(seq[:k] for k in range(1, n+1)
                                       if n%k == 0 and seq[:k]*(n//k) == seq)
        elif kind == 'F':
            raw = records.read(1024)
            assert len(raw) == 1024 and any(raw), tag
            data['frames'].setdefault(tag, []).append(unique.setdefault(raw,len(unique)))
        else:
            raise ValueError(line)
    states, frames = data['states'], data['frames']
    assert {s['page'] for s in states if not s['view']} == set(range(5))
    assert all(len(s['edges']) == 6 and all(i < len(states) for i, _ in s['edges']) for s in states)
    assert all(len(frames[tag]) == len(states) for tag in data['modes'])
    assert all(len(frames[tag+'Motion']) == (120 if m['pair'] else 16)
               for tag,m in data['modes'].items() if m['stream'] or m['pair'])
    assert len(set(frames['hold'])) > 50
    data['pixels'] = base64.b64encode(b''.join(unique)).decode('ascii')
    return data


PAGE = r"""<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'">
<title>AirBridge · 单键操作预览</title>
<style>
:root{color-scheme:light;--ink:#19232e;--quiet:#5b687a;--blue:#204ed2;--line:#dde1e6}
*{box-sizing:border-box}
body{margin:0;background:#f2f4f7;color:var(--ink);font:15px/1.55 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif}
button{color:inherit;font:inherit;border:0;cursor:pointer;background:none;padding:0;touch-action:manipulation;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none}
button:focus-visible{outline:3px solid #537bff;outline-offset:3px}
button:disabled{cursor:default;opacity:.45}
button:not(:disabled):active{transform:translateY(1px)}
h1,h2,p{margin:0}
svg{display:block}
.wrap{max-width:1240px;width:94%;margin:auto}
header,.row,nav,footer,.heading,.brand,.status{display:flex;align-items:center}
header,.row,footer,.heading{justify-content:space-between}
header{height:88px;border-bottom:1px solid #d8dde4}
.brand{gap:12px;font-size:22px;font-weight:720;letter-spacing:-.7px}
.brand span,.small{font-size:13px;color:var(--quiet);font-weight:500;letter-spacing:.2px}
.brand span{border-left:1px solid #c6ccd6;padding-left:14px;margin-left:4px}
.textBtn{display:inline-flex;gap:7px;align-items:center;font-size:13px;font-weight:550;color:#435067;padding:7px 3px}
.textBtn:hover{color:var(--blue)}
.heading{margin:32px 0 22px;align-items:flex-end;gap:12px}
h1{font-size:clamp(25px,2.6vw,34px);letter-spacing:-1px;line-height:1.25}
.heading p{margin-top:7px;color:var(--quiet)}
.tag{font:12px ui-monospace,Menlo,monospace;letter-spacing:1px;color:var(--quiet);padding-bottom:3px}
main{display:grid;grid-template-columns:minmax(0,1fr) minmax(308px,28%);gap:20px;align-items:stretch}
article,aside{border:1px solid var(--line);border-radius:21px;background:#fff;box-shadow:0 4px 10px #1c2e4804}
article{overflow:hidden;display:flex;flex-direction:column}
.stage{padding:18px 24px 24px;background:radial-gradient(ellipse 68% 70% at 50% 40%,#fff 0%,#edf0f4 86%);flex:1;display:flex;flex-direction:column}
.stage .row{z-index:1}
#place{font-size:15px;font-weight:620}
#number{font:13px ui-monospace,Menlo,monospace;color:var(--blue);margin-right:10px}
.rig{flex:1;display:grid;place-items:center;position:relative;margin:20px -8px 34px}
.unit{position:relative;width:100%;aspect-ratio:1160/390;isolation:isolate;-webkit-touch-callout:none;user-select:none;-webkit-user-select:none}
.unit:after{content:"";position:absolute;inset:82% 14% 1% 1%;background:#0c142d42;filter:blur(15px);border-radius:40%;z-index:-1}
.case{width:100%;height:100%;filter:drop-shadow(0 6px 4px #1822351f)}
#key{position:absolute;left:59.48%;top:32.82%;width:10.35%;height:30.77%;border-radius:50%;touch-action:none;transition:transform .07s;
background:radial-gradient(ellipse at 40% 15%,#ff5349,#ed2725 71%,#e9231e);border:1px solid #b91b17;
box-shadow:inset 0 2px 2px #ffb8a477,0 3px #a41112,0 5px 4px #080e38a1,0 0 0 3px #0d2774}
#key:hover{filter:brightness(1.08)}
#key.down,#key:active{transform:translateY(3%);box-shadow:inset 0 2px 7px #9e0e19,0 1px #771013,0 0 0 3px #102f80}
#key:focus-visible{outline-color:#fff;outline-offset:6px}
#screen{position:absolute;left:20.69%;top:22.56%;width:33.1035%;height:49.231%;overflow:hidden;background:#071014}
canvas{position:absolute;inset:0;display:block;width:100%;height:100%;image-rendering:pixelated;pointer-events:none}
#old{display:none}
.slide #old{display:block;animation:exit .2s ease-out forwards}
.slide #oled{animation:enter .2s ease-out forwards}
@keyframes exit{to{transform:translateX(-100%)}}
@keyframes enter{from{transform:translateX(100%)}}
.zoom .case,.zoom .unit:after{visibility:hidden}
.zoom #screen{width:64%;left:7%;height:auto;aspect-ratio:2;top:50%;transform:translateY(-50%);border-radius:2px;box-shadow:0 0 0 9px #14191e,0 0 0 10px #475461,0 12px 28px #11234747}
.zoom #key{left:78%}
nav{margin:0 auto;padding:4px;background:#dce1e8;border-radius:13px;width:min(100%,520px)}
nav button{padding:8px 0;flex:1;border-radius:10px;color:#4c586a;font-size:14px;font-weight:550}
nav button:hover{color:var(--blue)}
nav button[aria-pressed=true]{color:var(--blue);background:#fff;box-shadow:0 1px 3px #1821341a}
.pad{padding:20px 24px 22px}
.status{gap:10px;font-size:14px;min-height:26px;margin-bottom:15px}
.status svg{color:var(--blue);flex-shrink:0}
.shortcut{display:grid;grid-template-columns:repeat(4,1fr);gap:10px}
.shortcut button,.modes button{padding:12px 14px;text-align:left;border:1px solid var(--line);border-radius:12px;transition:background .13s,border-color .13s}
.shortcut strong{font-weight:620}
.shortcut button>span{display:flex;align-items:center;justify-content:space-between;gap:4px}
.shortcut small{display:block;color:var(--quiet);margin-top:4px;font-size:13px;white-space:nowrap}
kbd{font:12px ui-monospace,monospace;background:#f3f5f8;border:1px solid #e2e6ec;color:#627087;border-radius:5px;padding:2px 5px}
.shortcut button:enabled:hover,.modes button:hover{border-color:#9baeda;background:#f6f8ff}
aside{display:flex;flex-direction:column;padding:24px}
h2{font-size:18px;font-weight:650;letter-spacing:-.4px}
.modes{margin:18px 0 24px;display:grid;gap:9px;grid-template-columns:repeat(2,1fr)}
.modes button{display:flex;align-items:center;justify-content:center;font-size:14px;padding:11px 4px;text-align:center;font-weight:510;border-radius:10px}
.modes button[aria-pressed=true]{border-color:var(--blue);color:var(--blue);background:#eef3ff;box-shadow:inset 0 0 0 .5px var(--blue);font-weight:620}
.signal{margin-top:auto;border-top:1px solid var(--line);padding-top:19px;min-height:165px}
#signalName{font-size:15px;font-weight:640}
#strip{display:flex;gap:2px;height:27px;padding:7px 9px;background:#19222c;border-radius:7px;margin:14px 0;position:relative}
#strip i{flex:1;border-radius:1.5px}
#strip b{position:absolute;top:3px;bottom:3px;width:2px;border-radius:2px;background:#fff;box-shadow:0 0 3px #000}
#strip+div{position:relative}
#explain{color:var(--quiet);font-size:14px;line-height:1.7}
footer{margin:16px 0 28px;color:var(--quiet);font-size:13px;gap:10px;flex-wrap:wrap}
@media(max-width:1030px){
  main{grid-template-columns:minmax(0,1fr) 276px;gap:14px}
  aside,.pad{padding:18px}
  .shortcut{gap:7px}.shortcut button{padding:10px 8px}
  .stage{padding:14px 16px 20px}
  .rig{margin:18px -7px 26px}
  .modes{gap:7px;margin:14px 0 18px}
  .modes button{padding:10px 0}
  .signal{padding-top:14px}
}
@media(max-width:840px){
  .wrap{max-width:720px}
  header{height:66px}
  .heading{margin:22px 0 16px}
  main{grid-template-columns:1fr}
  aside{display:grid;grid-template-columns:1fr 1fr;column-gap:20px}
  aside>.row{grid-column:1/-1}
  .modes{margin-bottom:0}
  .signal{border:0}
  .rig{margin:20px -4px 30px}
}
@media(max-width:560px){
  body{font-size:14px}
  .wrap{width:94%}
  .heading .tag,.shortcut kbd,.brand span,footer span+span{display:none}
  .heading p{font-size:13px}
  article,aside{border-radius:16px}
  .stage{padding:10px 12px 14px}
  .rig{margin:20px -10px 25px}
  .unit:not(.zoom){width:111%;margin-right:-11%}
  .zoom #screen{box-shadow:0 0 0 5px #15191f,0 8px 16px #18223840}
  #key:before{content:"";position:absolute;inset:-8px;border-radius:50%}
  .pad{padding:13px 11px}
  .status{font-size:13px;gap:6px;margin-bottom:10px}
  .shortcut button{padding:8px 1px;text-align:center}
  .shortcut button>span{justify-content:center;font-size:14px}
  .shortcut small{font-size:11px;margin-top:2px}
  aside{display:block;padding:14px}
  .modes{grid-template-columns:repeat(3,1fr);margin:10px 0 14px}
  .modes button{font-size:13px;padding:9px 0}
  .modes button:last-child{grid-column:span 3}
  .signal{min-height:0;border-top:1px solid var(--line)}
  #strip{margin:10px 0;gap:1px}
  #explain{font-size:13px}footer{font-size:12px}
}
@media(prefers-reduced-motion:reduce){.slide #old{display:none}.slide #oled{animation:none}}
</style>
</head>
<body>
<div class="wrap">
<header>
  <div class="brand"><svg width="31" height="31" viewBox="0 0 32 32" aria-hidden="true"><rect width="32" height="32" rx="9" fill="#204ed2"/><path d="M5 22 14 7h4l9 15h-5L16 12l-6 10z" fill="white"/><circle cx="16" cy="22" r="2.4" fill="white"/></svg>AirBridge<span>AB-04</span></div>
  <button class="textBtn" id="restart"><svg aria-hidden="true" viewBox="0 0 20 20" width="17" height="17" fill="none" stroke="currentColor" stroke-width="1.65"><path d="M3 3v6h6M3 9A7.5 7.5 0 1 1 5 16"/></svg>重置预览</button>
</header>
<div class="heading">
  <div><h1>单键操作预览</h1><p>试试机身上的红键，或按住空格键。看到屏幕提示后松开。</p></div>
  <span class="tag">OLED 128 × 64 &nbsp; / &nbsp; RGB</span>
</div>
<main>
<article aria-label="设备模拟器">
  <section class="stage">
    <div class="row">
      <div><span id="number"></span><span id="place"></span></div>
      <button id="zoom" class="textBtn" aria-pressed="false"><svg aria-hidden="true" width="16" height="16" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5"><path d="M1.5 6V1.5H6m4 0h4.5V6m0 4v4.5H10m-4 0H1.5V10"/></svg><span id="zoomLabel">放大屏幕</span></button>
    </div>
    <div class="rig">
      <div class="unit" id="unit">
        <svg class="case" viewBox="0 0 1160 390" aria-hidden="true">
          <defs>
            <linearGradient id="shell" x2=".2" y2="1"><stop stop-color="#fff"/><stop offset="1" stop-color="#dedbd6"/></linearGradient>
            <linearGradient id="face" x2=".2" y2=".95"><stop stop-color="#343337"/><stop offset="1" stop-color="#17181c"/></linearGradient>
            <linearGradient id="blue" x2=".25" y2="1"><stop stop-color="#335bd8"/><stop offset="1" stop-color="#1841a8"/></linearGradient>
            <linearGradient id="brass" x2="0" y2="1"><stop stop-color="#9a5325"/><stop offset=".25" stop-color="#f9c470"/><stop offset=".6" stop-color="#df852f"/><stop offset="1" stop-color="#833415"/></linearGradient>
            <linearGradient id="rod" x2="0" y2="1"><stop stop-color="#24252b"/><stop offset=".26" stop-color="#484950"/><stop offset=".8" stop-color="#17181c"/><stop offset="1" stop-color="#292b30"/></linearGradient>
            <path id="vent" d="M0 0h14v91H0z" fill="#1c1d21" stroke="#c3beba" stroke-width="3"/>
            <path id="cap" d="M0 0h110" stroke="#66636a" stroke-width="10"/>
            <path id="slot" d="M0 0h37" stroke="#0b1745" stroke-width="11"/>
          </defs>
          <rect x="985" y="151" width="99" height="68" rx="10" fill="url(#brass)"/>
          <rect x="1072" y="147" width="88" height="76" rx="18" fill="url(#rod)"/>
          <path d="M1081 151v68m10-70v72" stroke="#0c1018" stroke-width="5" opacity=".64"/>
          <path d="M15 73 77 22H945L1003 77V322L949 380H72L15 324Z" fill="#b5b2ae" stroke="#a6a3a0" stroke-width="3"/>
          <path d="M15 65 77 10H945L1003 65V312L946 368H72L15 312Z" fill="url(#shell)" stroke="#c2bfb9" stroke-width="2"/>
          <path d="M38 66 90 15H931L981 66V300L933 347H89L38 301Z" fill="url(#face)" stroke="#15151a" stroke-width="4"/>
          <g stroke-linejoin="round" stroke-width="4">
            <path d="M48 76 103 23H165L211 66V281L167 329H101L49 285Z" fill="url(#shell)" stroke="#cccac9"/>
            <path d="M209 20H631L596 52H246Z" fill="url(#blue)" stroke="#2448ad"/>
            <path d="M259 26H391L377 40H245Z" fill="#e5e3df" stroke="#edece9"/>
            <rect x="213" y="67" width="438" height="236" rx="19" fill="url(#shell)" stroke="#b7b5b0"/>
            <rect x="230" y="78" width="404" height="212" rx="10" fill="#071014" stroke="#24262a"/>
            <path d="M244 312H598L631 339H211Z" fill="url(#shell)" stroke="#cecbc9"/>
            <path d="M667 66 705 23H795L854 66V287L807 333H708L667 292Z" fill="url(#blue)" stroke="#15389e"/>
            <path d="M856 22H926L971 69V229H869V65Z" fill="url(#shell)" stroke="#d5d3ce"/>
            <path d="M871 244H971V288L928 331H842L871 296Z" fill="#ed2c28" stroke="#c42120"/>
          </g>
          <path d="M97 63H151L132 90H78Z" fill="#e92c25"/>
          <path d="M886 51H930L917 73H873Z" fill="#e92c25"/>
          <g transform="translate(96 133)skewX(-14)">
            <use href="#vent"/><use href="#vent" x="22"/><use href="#vent" x="44"/><use href="#vent" x="66"/><use href="#vent" x="88"/>
            <rect id="led" x="23" y="2" width="12" height="87"/>
          </g>
          <g transform="translate(882 120)scale(.7 1)"><use href="#cap"/><use href="#cap" y="29"/><use href="#cap" y="58"/></g>
          <g transform="translate(793 91)rotate(-38)scale(.75)"><use href="#slot"/><use href="#slot" y="25"/><use href="#slot" y="50"/></g>
          <circle cx="725" cy="72" r="23" fill="url(#shell)" stroke="#132d74" stroke-width="3"/>
          <text x="396" y="335" font-family="Arial,sans-serif" font-size="25" font-weight="800" fill="#32343a" letter-spacing="8">LINK</text>
          <path d="M331 318l-9 16m25-16-9 16m25-16-9 16" stroke="#56565c" stroke-width="9"/>
        </svg>
        <button id="screen" aria-label="切换屏幕缩放"><canvas id="old" width="128" height="64"></canvas><canvas id="oled" width="128" height="64"></canvas></button>
        <button id="key" aria-label="机身红键，单击、双击或按住后松开" aria-keyshortcuts="Space"></button>
      </div>
    </div>
    <nav id="pages" aria-label="直接查看页面"></nav>
  </section>
  <div class="pad">
    <div class="status"><svg aria-hidden="true" width="17" height="17" viewBox="0 0 18 18" fill="none" stroke="currentColor" stroke-width="1.5"><circle cx="9" cy="9" r="7.8"/><path d="M9 8v5M9 5v1.6"/></svg><span id="tip" role="status"></span></div>
    <div class="shortcut" id="shortcuts">
      <button data-event="0"><span><strong>单击</strong><kbd>→</kbd></span><small id="tapLabel">下一页</small></button>
      <button data-event="2"><span><strong>长按</strong><kbd>↵</kbd></span><small id="holdLabel"></small></button>
      <button data-event="3"><span><strong>超长按</strong><kbd>Esc</kbd></span><small id="backLabel"></small></button>
      <button data-event="1"><span><strong>双击</strong><kbd>D</kbd></span><small>无声试听</small></button>
    </div>
  </div>
</article>
<aside>
  <div class="row"><h2>模拟场景</h2><span class="small">示例数据</span></div>
  <div id="modes" class="modes"></div>
  <section class="signal">
    <div class="row"><span id="signalName"></span><span class="small">RGB · 3.2 秒</span></div>
    <div id="strip" aria-hidden="true"></div>
    <p id="explain"></p>
  </section>
</aside>
</main>
<footer><span>离线模拟，不连接设备。试听、重启和重新配网仅在本页生效。</span><span>画面与灯色由固件生成</span></footer>
</div>
<script>
'use strict';
const D=__FIRMWARE__;
const [HOLD,BACK,ARM,DOUBLE]=D.timing;
const $=id=>document.getElementById(id), state=()=>D.states[index];
const bytes=Uint8Array.from(atob(D.pixels),c=>c.charCodeAt(0));
const ctx=$('oled').getContext('2d',{alpha:false}), image=ctx.createImageData(128,64);
const key=$('key'), screenButton=$('screen'), pages=$('pages'), modes=$('modes');
const pageNames=['播放','音质','网络','设备','菜单'];
const details=['音频参数','会话统计','系统信息','蓝牙连接'];
const items=['蓝牙配对','音箱试听','重启设备','重新配网','返回'];
const signal={
  live:['双路转发','青绿短闪','左右音箱分开接收 ALAC 音频。长按查看采样率和缓冲。'],
  single:['单路转发','青绿短闪','单个音箱接收 L16 立体声音频，屏幕右下角显示 2CH。'],
  loss:['发包丢失','红色双闪','有音频包在重试后仍未发出。到音质页长按，可查看丢包数和最大发包延迟。'],
  gap:['缓冲欠载','橙色双闪','音频缓冲一度耗尽，GAP 记录欠载次数。欠载时也可能没有丢包。'],
  retx:['音箱重传','青绿短闪','音箱请求补发，设备仍在转发。音质详情中 ASK 是请求数，RETX 是补发数。'],
  linked:['蓝牙已连接','绿色常亮','手机已连接，当前没有播放。双击红键即可模拟 6 秒声道试听。'],
  idle:['等待蓝牙','白色呼吸','设备等待手机连接。可在菜单选择「蓝牙配对」，开启 120 秒配对窗口。'],
  pair:['开放配对','蓝色快闪','配对窗口开启 120 秒。播放页显示剩余时间，结束后回到等待蓝牙。'],
  offline:['网络离线','紫色慢闪','设备正在等待 Wi-Fi 连接。网络页会在连接后显示信号、信道和 IP 地址。'],
  setup:['等待配网','琥珀慢闪','等待涂鸦 App 配网。超长按模拟重启，未配网时仍会进入配网页。'],
  demo:['声道试听','青绿短闪','正在模拟向左右音箱发送声道提示音，6 秒后自动结束。'],
  hold:['','白色常亮','现在松开执行确认，继续按住可取消并返回。'],
  back:['','紫色常亮','松开即可返回，不会执行当前选中的操作。'],
  extended:['','橙红常亮','已连接屏幕时，继续按住也不会直接触发重新配网。'],
  armed:['','红橙交替','正在确认重新配网。单击切换选项，长按确认。超时会自动取消。']
};
signal.demoBT=signal.demo;
const help=[
  '单击切换页面，长按查看音频参数。双击可在暂停时试听。',
  '长按查看本次会话的发包、丢包和重传统计。',
  '屏幕显示信号强度、信道和 IP。长按查看设备名与固件版本。',
  '长按查看蓝牙配对数和当前连接数。',
  '长按进入菜单，选择配对、试听、重启或重新配网。'
];
const tips={
  busy:'请先暂停。切到「蓝牙已连接」后再双击试听。',
  unplug:'请先断开手机。切到「等待蓝牙」后再开始配对。',
  target:'当前无法试听，请选择网络已连接的场景。'
};
let mode='live', index=0, sessionStart=0, pairUntil=0, verifyUntil=0, testUntil=0;
let notice='',noticeUntil=0, pending=0, pressed=null, pressTime=0, second=false;
let lastFrame=-1,lastColor=-1,lastSignal='',lastText='',lastCursor=-1, cursor, slideTimer;
const now=()=>performance.now();
const home=page=>D.states.findIndex(s=>s.page===page && !s.view);
function button(parent,label,fn){
  const b=document.createElement('button');
  b.textContent=label; b.onclick=fn; parent.appendChild(b); return b;
}
const navButtons=pageNames.map((label,page)=>button(pages,label,()=>{
  cancelPress(); clearNotice(); verifyUntil=0; go(home(page)); refresh();
}));
const sceneButtons={};
for(const id of Object.keys(D.modes)){
  if(!id.startsWith('demo')) sceneButtons[id]=button(modes,signal[id][0],()=>selectScene(id));
}
function setZoom(on){
  $('unit').classList.toggle('zoom',on);
  $('zoom').setAttribute('aria-pressed',String(on));
  $('zoomLabel').textContent=on?'查看机身':'放大屏幕';
}
$('zoom').onclick=screenButton.onclick=()=>setZoom(!$('unit').classList.contains('zoom'));
$('restart').onclick=()=>{setZoom(false);selectScene('live')};
function paint(id){
  if(id===lastFrame) return;
  lastFrame=id;
  for(let y=0;y<64;y++) for(let x=0;x<128;x++){
    const lit=bytes[id*1024+(y>>3)*128+x]&(1<<(y&7));
    const p=(y*128+x)*4;
    image.data[p]=lit?203:7;
    image.data[p+1]=lit?248:16;
    image.data[p+2]=lit?255:20;
    image.data[p+3]=255;
  }
  ctx.putImageData(image,0,0);
}
function go(next){
  const before=state();
  index=next;
  if(state().timeout && !before.timeout) verifyUntil=now()+state().timeout;
  if(!state().timeout) verifyUntil=0;
  if(before.page!==state().page && lastFrame>=0){
    $('old').getContext('2d').drawImage($('oled'),0,0);
    screenButton.classList.remove('slide');
    void screenButton.offsetWidth;
    screenButton.classList.add('slide');
    clearTimeout(slideTimer);
    slideTimer=setTimeout(()=>screenButton.classList.remove('slide'),210);
  }
}
function clearNotice(){notice='';noticeUntil=0}
function warn(id){notice=id;noticeUntil=now()+1800}
function selectScene(id){
  cancelPress(); clearNotice();
  sessionStart=now(); mode=id; testUntil=0;
  pairUntil=id==='pair'?sessionStart+120000:0;
  go(home(['loss','gap','retx'].includes(id)?1:0));
  refresh();
}
function dispatch(e){
  const m=D.modes[mode];
  if(m.setup){
    if(e===3 || e===4) selectScene('setup');
    return;
  }
  clearNotice();
  const [next,action]=state().edges[e];
  go(next);
  if(action==='pair'){
    if(m.phone) warn('unplug');
    else {
      pairUntil=now()+120000;
      if(!testUntil && m.wifi) mode='pair';
    }
  }
  if(action==='test'){
    if(m.stream) warn('busy');
    else if(!m.wifi) warn('target');
    else {testUntil=now()+6000;mode=m.phone?'demoBT':'demo'}
  }
  if(action==='reboot') selectScene('idle');
  if(action==='reset') selectScene('setup');
  refresh();
}
function cancelPress(){
  pressed=null; second=false; clearTimeout(pending); pending=0; key.classList.remove('down');
}
function down(id){
  if(pressed!==null) return;
  second=!!pending; clearTimeout(pending); pending=0;
  pressed=id; pressTime=now(); key.classList.add('down');
}
function up(id){
  if(pressed!==id) return;
  const duration=now()-pressTime;
  pressed=null; key.classList.remove('down');
  if(duration>=HOLD) dispatch(second?0:duration>=ARM?4:duration>=BACK?3:2);
  else if(state().view) dispatch(0);
  else if(second) dispatch(1);
  else pending=setTimeout(()=>{pending=0;dispatch(0)},DOUBLE);
  second=false; refresh();
}
key.onpointerdown=e=>{
  if(!e.isPrimary || e.button!==0) return;
  e.preventDefault(); key.setPointerCapture(e.pointerId); down(e.pointerId);
};
key.onpointerup=e=>up(e.pointerId);
key.onlostpointercapture=key.onpointercancel=e=>{if(pressed===e.pointerId) cancelPress()};
key.oncontextmenu=e=>e.preventDefault();
key.onclick=e=>{if(!e.detail) dispatch(0)};
window.addEventListener('blur',cancelPress);
const shortcuts=[...$('shortcuts').querySelectorAll('button')];
for(const b of shortcuts) b.onclick=()=>{cancelPress();dispatch(Number(b.dataset.event))};
window.addEventListener('keydown',e=>{
  if(e.ctrlKey||e.altKey||e.metaKey) return;
  if(e.code==='Space'){
    e.preventDefault(); if(!e.repeat) down('space'); return;
  }
  if(e.key==='Enter' && document.activeElement?.tagName==='BUTTON' && document.activeElement!==key && document.activeElement.matches(':focus-visible')) return;
  const event={ArrowRight:0,Enter:2,Escape:3,d:1,D:1}[e.key];
  if(typeof event==='number'){
    e.preventDefault();
    if(!e.repeat){cancelPress();dispatch(event)}
  }
});
window.addEventListener('keyup',e=>{if(e.code==='Space'){e.preventDefault();up('space')}});
// Amplify the low-current component values for a monitor; timings are unmodified.
function color(rgb){
  if(!rgb) return '#343c47';
  const c=[16,8,0].map(n=>Math.min(255,Math.round(255*Math.pow(((rgb>>n)&255)/24,.64))));
  return 'rgb('+c.join(',')+')';
}
function led(id,elapsed){
  const samples=D.lights[id], tick=Math.floor(elapsed/20), pos=tick%160;
  if(id!==lastSignal || pos<lastCursor){
    lastSignal=id;
    $('signalName').textContent=signal[id][1];
    $('explain').textContent=signal[id][2];
    const strip=$('strip'); strip.replaceChildren();
    for(let i=0;i<160;i+=2){
      const bar=document.createElement('i');
      bar.style.background=color(samples[(tick-pos+i)%samples.length]); strip.appendChild(bar);
    }
    cursor=document.createElement('b');strip.appendChild(cursor);
  }
  if(pos!==lastCursor || !cursor.style.left) cursor.style.left='calc(9px + '+pos/160*100+'% - '+pos/160*18+'px)';
  lastCursor=pos;
  const rgb=samples[tick%samples.length];
  if(rgb===lastColor) return;
  lastColor=rgb;
  $('led').style.fill=rgb?color(rgb):'#1c1d21';
  $('led').style.filter=rgb?'drop-shadow(0 0 7px '+color(rgb)+') drop-shadow(0 0 13px '+color(rgb)+')':'none';
}
function labels(m,s,t,ms){
  const key=[mode,index,notice,ms>=BACK?3:ms>=HOLD?2:ms>=140?1:0,
             Math.ceil(Math.max(0,verifyUntil-t)/1000),Math.ceil(Math.max(0,testUntil-t)/1000)].join('/');
  if(lastText===key) return;
  lastText=key;
  const page=pageNames[s.page];
  const title=s.view===4?'发包迟延分布':s.view===1?details[s.page]:s.view===2?items[s.item]:s.view===3?'确认'+items[s.item]:'';
  $('place').textContent=m.setup?'配网':page+(title?' · '+title:'');
  $('number').textContent=m.setup?'AB-04':('0'+(s.page+1)+' / 05');
  $('tapLabel').textContent=s.view===3?'切换选项':s.view===2?'下一项':'下一页';
  $('holdLabel').textContent=HOLD/1000+' 秒确认';
  $('backLabel').textContent=BACK/1000+' 秒返回';
  navButtons.forEach((b,i)=>{b.disabled=!!m.setup;b.setAttribute('aria-pressed',String(!m.setup&&s.page===i))});
  for(const b of shortcuts) b.disabled=m.setup?b.dataset.event!=='3':b.dataset.event==='1' && !!s.view;
  for(const [id,b] of Object.entries(sceneButtons)) b.setAttribute('aria-pressed',String(id===mode));
  let text=help[s.page];
  if(s.view===1) text='长按返回'+page+'页，或单击切换到下一页。';
  if(s.view===1 && s.page===1 && mode!=='single') text='TX L/R 显示同一帧左右两包的最大发送间隔，不能据此推断音箱出声时间差。';
  if(s.view===1 && s.page===1) text+=' 再按约 1 秒松开，查看每包发送迟延分布。';
  if(s.view===4) text='横轴是各档迟延下限，单位毫秒。P95 对应约 95% 成功原包所在的迟延上界。';
  if(s.view===2) text='单击切换选项，长按选择「'+items[s.item]+'」。';
  if(s.view===3) text='已选「'+(s.accept?'确定':'取消')+'」，单击切换，长按确认。'+Math.ceil((verifyUntil-t)/1000)+' 秒后自动取消。';
  if(testUntil) text='正在模拟声道试听，剩余 '+Math.ceil((testUntil-t)/1000)+' 秒。页面不会发声。';
  if(notice) text=tips[notice];
  if(ms>=140) text=ms>=BACK?'松开返回。':ms>=HOLD?'松开确认，继续按住可返回。':'继续按住，直到屏幕提示松开。';
  if(m.setup) text=ms>=BACK?'松开模拟重启，仍将回到配网页。':'超长按可模拟重启，选择其他场景可继续操作。';
  if($('tip').textContent!==text) $('tip').textContent=text;
}
function refresh(){
  const t=now();
  if(verifyUntil && t>=verifyUntil) go(state().edges[5][0]);
  if(notice && t>=noticeUntil) clearNotice();
  if(pairUntil && t>=pairUntil){pairUntil=0;if(mode==='pair') mode='idle'}
  if(testUntil && t>=testUntil){
    testUntil=0;mode=mode==='demoBT'?'linked':pairUntil?'pair':'idle';
  }
  const s=state(),m=D.modes[mode],ms=pressed===null?0:t-pressTime;
  const tick=Math.min(Math.floor(ms/20),D.frames.hold.length-1);
  let id=D.frames[mode][index];
  if(index===0 && m.stream) id=D.frames[mode+'Motion'][Math.floor((t-sessionStart)/115)%16];
  if(index===0 && !m.stream && pairUntil) id=D.frames.pairMotion[120-Math.ceil((pairUntil-t)/1000)];
  if(notice) id=D.frames[notice][0];
  if(!m.setup && D.frames.hold[tick]!==D.frames.hold[0]) id=D.frames.hold[tick];
  paint(id);
  led(m.setup?mode:s.view===3&&s.item===3?'armed':ms>=ARM?'extended':ms>=BACK?'back':ms>=HOLD?'hold':mode,t-sessionStart);
  labels(m,s,t,ms);
}
selectScene('live');
setInterval(refresh,20);
</script>
<script type="text/plain" id="font-license">
__LICENSE__
</script>
</body>
</html>
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, nargs='?',
                        default=ROOT.parent/'outputs'/'AirBridge-OLED.html')
    parser.add_argument('--check', action='store_true', help='verify the snapshot without writing')
    args = parser.parse_args()
    data = capture()
    notice = (ROOT/'NOTICE').read_text(encoding='utf-8')
    font = notice[notice.index('AirBridge face'):]+(ROOT/'OFL-1.1.txt').read_text(encoding='utf-8')
    font = '\n'.join(line.rstrip() for line in font.splitlines())
    page = PAGE.replace('__FIRMWARE__', json.dumps(data,separators=(',', ':'))).replace('__LICENSE__',font)
    if args.check:
        if page != args.output.read_text(encoding='utf-8'):
            parser.error(f'{args.output} needs regeneration')
    else:
        args.output.parent.mkdir(exist_ok=True,parents=True)
        args.output.write_text(page,encoding='utf-8')
    print(f"{args.output.name}: {len(data['states'])} states, "
          f"{len(base64.b64decode(data['pixels']))//1024} unique frames, "
          f"{len(page.encode())} bytes")


if __name__ == '__main__':
    main()
