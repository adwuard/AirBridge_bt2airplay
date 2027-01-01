#include "controls.h"
#include "face.h"
#include <stdio.h>
#include <string.h>

enum key_event key_update(key_state *s, bool pressed, int64_t ms)
{
    if (pressed != s->raw) { s->changed = ms; s->raw = pressed; }
    // Ignore a key held through startup or display failure. Reset every
    // pending gesture and require a stable release before accepting a new one.
    if (s->wait_release) {
        if (!pressed && ms-s->changed>=35) *s=(key_state){0};
        return NONE;
    }
    if (s->stable != pressed && ms - s->changed >= 35) {
        s->stable = pressed;
        if (pressed) s->start = s->changed;
        else {
            int64_t duration = s->changed - s->start;
            if (duration >= HOLD_MS) {
                if (s->tap_deadline) {
                    s->tap_deadline=0;
                    return TAP; // Never turn a pending navigation tap into a hold.
                }
                return duration >= ARM_MS ? EXTENDED : duration >= BACK_MS ? BACK : CONFIRM;
            }
            if (s->immediate) { s->tap_deadline=0; return TAP; }
            if (s->tap_deadline) {
                s->tap_deadline = 0;
                return DOUBLE_TAP;
            }
            s->tap_deadline = ms + DOUBLE_MS;
        }
    }
    if (s->tap_deadline && ms >= s->tap_deadline && !s->raw && !s->stable) {
        s->tap_deadline = 0;
        return TAP;
    }
    return NONE;
}

static const enum ui_action menu[] = { UI_PAIR, UI_TEST, UI_REBOOT, UI_RESET, UI_NONE };
enum { ITEMS = sizeof(menu)/sizeof(menu[0]) };

// Actions only fire on release. A long hold can always pass through the
// confirmation band to return without activating the highlighted item.
enum ui_action ui_update(ui_state *s, enum key_event event, bool display, int64_t now)
{
    if (s->verify_until && now >= s->verify_until) {
        s->verify_until=0;
        s->accept=false;
        if (s->view==VERIFY) s->view=LIST;
        return UI_NONE;
    }
    if (event==NONE) return UI_NONE;
    s->notice=QUIET;
    if (!display) {
        if (s->verify_until) {
            s->verify_until=0;
            return event==CONFIRM ? UI_RESET : UI_NONE;
        }
        if (event==EXTENDED) s->verify_until=now+5000;
        return event==TAP ? UI_PAIR : event==DOUBLE_TAP ? UI_TEST : UI_NONE;
    }
    if (event==BACK || event==EXTENDED) {
        if (s->view==VERIFY) s->view=LIST;
        else if (s->view!=OVERVIEW) s->view=OVERVIEW;
        else s->page=NOW_PLAYING;
        s->verify_until=0;
        s->accept=false;
        return UI_NONE;
    }
    if (s->view==VERIFY) {
        if (event==TAP) { s->accept=!s->accept; return UI_NONE; }
        bool confirmed=s->accept && event==CONFIRM;
        s->view=LIST;
        s->accept=false;
        s->verify_until=0;
        return confirmed ? menu[s->item] : UI_NONE;
    }
    if (event==DOUBLE_TAP) return s->view==OVERVIEW ? UI_TEST : UI_NONE;
    if (s->view==LIST) {
        if (event==TAP) { s->item=(s->item+1)%ITEMS; return UI_NONE; }
        enum ui_action action=menu[s->item];
        if (action==UI_REBOOT || action==UI_RESET) {
            s->view=VERIFY;
            s->verify_until=now+12000;
            s->accept=false;
            return UI_NONE;
        }
        s->view=OVERVIEW;
        if (action) s->page=NOW_PLAYING;
        return action;
    }
    if (event==TAP) {
        s->page=(s->page+1)%PAGE_COUNT;
        s->view=OVERVIEW;
    } else if (s->view==DETAIL && s->page==QUALITY) s->view=DELAY_HISTOGRAM;
    else if (s->view==DETAIL || s->view==DELAY_HISTOGRAM) s->view=OVERVIEW;
    else if (s->page==MENU) { s->view=LIST; s->item=0; }
    else s->view=DETAIL;
    return UI_NONE;
}

// SSD1306 horizontal addressing. All drawing is clipped to the panel.
static void dot(uint8_t *p,int x,int y)
{
    if ((unsigned)x<128 && (unsigned)y<64) p[128*(y>>3)+x]|=1u<<(y&7);
}
static void bar(uint8_t *p,int x,int y,int w,int h)
{
    for (int i=0;i<w;i++) for (int j=0;j<h;j++) dot(p,x+i,y+j);
}
static void invert(uint8_t *p,int x,int y,int w,int h)
{
    for (int i=x;i<x+w && i<128;i++) for (int j=y;j<y+h && j<64;j++)
        p[128*(j>>3)+i]^=1u<<(j&7);
}

static int glyph(const unsigned char **ptr)
{
    const unsigned char *s=*ptr;
    if (*s>=32 && *s<=126) { *ptr=s+1; return *s-32; }
    for (unsigned i=95;i<sizeof(face)/sizeof(face[0]);i++) {
        size_t n=strlen(face[i].text);
        if (!strncmp((const char *)s,face[i].text,n)) { *ptr=s+n; return (int)i; }
    }
    return -1;
}

static int width(const char *s)
{
    if (!s) return -1;
    const unsigned char *c=(const unsigned char *)s;
    int length=0;
    while (*c) {
        int i=glyph(&c);
        if (i<0) return -1;
        length+=face[i].width;
    }
    return length;
}
static void text(uint8_t *p,int x,int y,const char *s)
{
    const unsigned char *c=(const unsigned char *)s;
    while (c && *c) {
        int i=glyph(&c);
        if (i<0 || x+(int)face[i].width>128) break;
        for (unsigned a=0;a<face[i].width;a++,x++)
            for (int j=0;j<16;j++) if (face[i].bits[j]&(0x8000u>>a)) dot(p,x,y+j);
    }
}
static void center(uint8_t *p,int y,const char *s)
{
    int w=width(s);
    if (w>0 && w<=128) text(p,(128-w)/2,y,s);
}

// Compact 5 x 7 face for the instrument readouts. Columns run top to bottom.
static const uint8_t small[][5]={
    {62,65,65,65,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,1,113,9,7},
    {54,73,73,73,54},{38,73,73,73,62},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},
    {8,8,8,8,8},{0,96,96,0,0},{64,48,8,6,1},{99,19,8,100,99},{0,54,54,0,0},
};
static void label(uint8_t *p,int x,int y,const char *s,int scale)
{
    for (;*s && x+5*scale<=128;s++,x+=6*scale) {
        const char *tables="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-./%:";
        const char *c=strchr(tables,*s);
        if (!c) continue;
        const uint8_t *g=small[c-tables];
        for (int i=0;i<5;i++) for (int j=0;j<7;j++)
            if (g[i]&(1<<j)) bar(p,x+i*scale,y+j*scale,scale,scale);
    }
}
enum icon { SOUND, WAVE, WIFI, PHONE, LIST_ICON, BLUETOOTH, BOX, ARROW, POWER, RETURN, ALERT };
static void icon(uint8_t *p,int x,int y,enum icon sym)
{
    static const uint16_t shapes[][12]={
        {0x040,0x0c8,0x148,0xe44,0x852,0x852,0x852,0x852,0xe44,0x148,0x0c8,0x040},
        {0,0x080,0x080,0x088,0x288,0xaaa,0xaaa,0x288,0x088,0x080,0x080,0},
        {0,0x1f8,0x606,0x801,0x0f0,0x306,0x400,0x060,0x090,0,0x060,0x060},
        {0x3fc,0x204,0x264,0x204,0x204,0x204,0x204,0x204,0x204,0x264,0x204,0x3fc},
        {0,0xcff,0xcff,0,0,0xcff,0xcff,0,0,0xcff,0xcff,0},
        {0x040,0x060,0x450,0x248,0x150,0x0e0,0x0e0,0x150,0x248,0x450,0x060,0x040},
        {0x3fc,0x204,0x264,0x204,0x204,0x2f4,0x294,0x294,0x2f4,0x204,0x204,0x3fc},
        {0,0x100,0x080,0x040,0x020,0x010,0x020,0x040,0x080,0x100,0,0},
        {0x060,0x060,0x264,0x462,0x861,0x801,0x801,0x402,0x204,0x1f8,0,0},
        {0,0,0x100,0x200,0x7f8,0x204,0x102,0x002,0x004,0x3f8,0,0},
        {0x060,0x090,0x090,0x108,0x168,0x264,0x264,0x402,0x462,0x801,0xfff,0}
    };
    for (int j=0;j<12;j++) for (int i=0;i<12;i++)
        if (shapes[sym][j]&(0x800>>i)) dot(p,x+i,y+j);
}
static void header(uint8_t *p,enum icon sym,const char *title,int page)
{
    icon(p,1,0,sym);
    label(p,18,3,title,1);
    if (page>=0) for (int i=0;i<PAGE_COUNT;i++)
        bar(p,92+i*7,5,i==page?6:2,3);
    else icon(p,115,0,RETURN);
}

static void setup_screen(uint8_t *p,const screen_info *v)
{
#ifdef AIRBRIDGE_TUYA
    if (!v->name) {
        header(p,ALERT,"AIRBRIDGE",-1);
        center(p,23,"No license");
        center(p,46,"请先授权");
        return;
    }
    header(p,WIFI,"WI-FI  2.4 GHZ",-1);
    center(p,17,"涂鸦 App 配网");
    center(p,41,v->name);
    invert(p,41,40,46,18);
#else
    char title[48];
    snprintf(title,sizeof title,"管理码 %.4s",v->code?v->code:"----");
    center(p,0,title);
    invert(p,0,0,128,16);
    center(p,16,v->name);
    center(p,32,v->key);
    center(p,48,"192.168.4.1");
#endif
}
static void scaled_meter(uint8_t *p,int x,int y,int w,unsigned n,unsigned max)
{
    if (!max) return;
    if (n>max) n=max;
    for (int i=0;i<w;i+=3) bar(p,x+i,y+(i*max<(uint64_t)n*w?0:3),2,
                                 i*max<(uint64_t)n*w?5:2);
}
static const char *codec(unsigned value)
{
    return value==2?"ALAC":value==1?"L16":"--";
}
static void playback(uint8_t *p,const screen_info *v)
{
    char b[40];
    header(p,v->paired ? BLUETOOTH : SOUND,"AIRBRIDGE",NOW_PLAYING);
    if (v->sending) {
        icon(p,1,23,BOX);
        if (v->dual) icon(p,115,23,BOX);
        else icon(p,115,23,SOUND);
        // Playback level animation. The QoS histogram has a separate view.
        static const uint8_t wave[]={4,6,3,7,10,6,4,9,12,8,5,4,7,3,6,5};
        unsigned level=v->level>32768 ? 32768 : v->level;
        for (int i=0;i<16;i++) {
            unsigned n=wave[(i+v->now/115)%16];
            int h=level ? 1+n*(level+4096)/36864 : 0;
            bar(p,17+i*6,29-h,4,2*h+1);
        }
        label(p,3,51,codec(v->q.codec),1);
        invert(p,0,47,30,15);
        if (v->q.kbps) snprintf(b,sizeof b,"%u KBPS",v->q.kbps);
        else strcpy(b,"-- KBPS");
        label(p,36,51,b,1);
        label(p,109,51,v->dual?"L/R":"2CH",1);
        return;
    }
    if (v->pairing_s && !v->paired) {
        center(p,16,"蓝牙配对");
        snprintf(b,sizeof b,"%u S",v->pairing_s);
        label(p,65-6*(int)strlen(b),35,b,2);
        scaled_meter(p,4,57,120,v->pairing_s,120);
        return;
    }
    const char *status;
    if (!v->online) status="连接 Wi-Fi";
    else if (v->blocked) status="转发已停止";
    else if (v->live) status="连接音箱";
    else if (!v->id || !*v->id) {
#ifdef AIRBRIDGE_TUYA
        status="App 选音箱";
#else
        status="网页选音箱";
#endif
    } else if (v->result && v->result!=-2) {
        snprintf(b,sizeof b,"错误 %d",v->result);
        status=b;
    } else status=v->paired?"蓝牙已连接":"等待蓝牙";
    center(p,18,status);
    if (v->paired) center(p,43,v->dual?"双音箱":"单音箱");
    else center(p,43,"单击翻页");
}
static void show_device(uint8_t *p,int y,const char *symbol,const char *name,const char *fallback)
{
    label(p,4,y+4,symbol,1);
    invert(p,1,y+1,17,13);
    int len=width(name);
    text(p,23,y,len>0 && len<=104 ? name : fallback);
}
static void session_count(uint8_t *p,int y,const char *name,unsigned count)
{
    char b[12];
    snprintf(b,sizeof b,"%u",count);
    label(p,2,y,name,1);
    label(p,29,y,b,1); // Ten digits end at x=87. Keep x=88..90 clear.
}
static void detail(uint8_t *p,const screen_info *v)
{
    char b[40];
    const audio_quality *q=&v->q;
    switch (v->ui.page) {
    case NOW_PLAYING:
        header(p,WAVE,"AUDIO",-1);
        if (v->rate) snprintf(b,sizeof b,"SBC  %u Hz",v->rate);
        else strcpy(b,"SBC  --");
        text(p,2,14,b);
        snprintf(b,sizeof b,"%s  44.1 kHz",codec(q->codec));
        text(p,2,30,v->sending?b:"AirPlay  --");
        snprintf(b,sizeof b,"%u/%u ms",q->buffer_ms,v->target_ms);
        text(p,2,46,b);
        break;
    case QUALITY:
        header(p,WAVE,"SESSION",-1);
        session_count(p,17,"TX",q->sent);
        session_count(p,28,"LOST",q->lost);
        session_count(p,39,"ASK",q->requests);
        session_count(p,50,"RETX",q->resent);
        if (v->dual) {
            unsigned us=q->pair_max_us;
            label(p,91,17,"TX L/R",1);
            if (!q->pairs) strcpy(b,"--");
            else if (us<1000) snprintf(b,sizeof b,"%uUS",us);
            else if (us<99950) {
                unsigned tenths=(us+50)/100;
                snprintf(b,sizeof b,"%u.%uMS",tenths/10,tenths%10);
            } else if (us<9999500) snprintf(b,sizeof b,"%uMS",(us+500)/1000);
            else snprintf(b,sizeof b,"%uS",us/1000000);
            label(p,91,28,b,1);
        }
        snprintf(b,sizeof b,"%uMS",q->late_ms);
        label(p,91,50,b,1);
        label(p,91,39,"LATE",1);
        break;
    case NETWORK:
        header(p,WIFI,"SYSTEM",-1);
        center(p,15,v->name);
        snprintf(b,sizeof b,"FW %.13s",v->version?v->version:"--");
        center(p,32,b);
        center(p,48,"长按返回");
        break;
    default:
        header(p,BLUETOOTH,"BLUETOOTH",-1);
        snprintf(b,sizeof b,"已配对 %u",v->phones);
        center(p,15,b);
        center(p,31,v->paired?"已连接 1":"已连接 0");
        center(p,47,"长按返回");
        break;
    }
}

static void delay_histogram(uint8_t *p,const audio_quality *q)
{
    static const char *labels[]={"0","2","4","8","16","32+"};
    uint64_t total=0;
    for (int i=0;i<6;i++) total+=q->delay[i];
    header(p,WAVE,"TX DELAY MS",-1);
    if (!total) { center(p,28,"--"); return; }
    uint64_t threshold=(total*95+99)/100, cumulative=0;
    unsigned percentile=0;
    for (int i=0;i<6;i++) {
        unsigned h=(unsigned)((q->delay[i]*24ull+total/2)/total);
        if (!h && q->delay[i]) h=1;
        int x=4+21*i;
        if (h) bar(p,x,48-h,14,h);
        bar(p,x,49,14,1);
        label(p,x+(14-(int)strlen(labels[i])*6)/2,54,labels[i],1);
        if (cumulative<threshold) percentile=i;
        cumulative+=q->delay[i];
    }
    char caption[22];
    if (percentile==5) strcpy(caption,"P95 32+ MS");
    else snprintf(caption,sizeof caption,"P95 < %u MS",2u<<percentile);
    label(p,2,14,caption,1);
}

static void overview(uint8_t *p,const screen_info *v)
{
    char b[48];
    const audio_quality *q=&v->q;
    switch (v->ui.page) {
    case NOW_PLAYING: playback(p,v); break;
    case QUALITY: {
        header(p,q->flags?ALERT:WAVE,"QOS",QUALITY);
        if (q->kbps) snprintf(b,sizeof b,"%u",q->kbps);
        else strcpy(b,"--");
        label(p,2,17,b,2);
        label(p,5+(int)strlen(b)*12,24,"KBPS",1);
        label(p,95,19,q->flags&Q_LOSS?"LOSS":q->flags&Q_GAP?"GAP":q->flags?"RETX":v->sending?"LIVE":"IDLE",1);
        invert(p,91,16,35,13);
        scaled_meter(p,2,37,74,q->buffer_ms,v->target_ms);
        snprintf(b,sizeof b,"%uMS",q->buffer_ms);
        label(p,81,36,b,1);
        uint64_t all=(uint64_t)q->sent+q->lost;
        unsigned bp=all?(unsigned)((10000ull*q->lost+all/2)/all):0;
        if (all) snprintf(b,sizeof b,"LOSS %u.%02u%%",bp/100,bp%100);
        else strcpy(b,"LOSS --");
        label(p,2,53,b,1);
        snprintf(b,sizeof b,"GAP %u",q->gaps>999?999:q->gaps);
        label(p,81,53,b,1);
        break;
    }
    case NETWORK:
        header(p,WIFI,"WI-FI",NETWORK);
        if (v->online && v->rssi<0) snprintf(b,sizeof b,"%d",v->rssi);
        else strcpy(b,"--");
        label(p,2,18,b,2);
        label(p,55,25,"DBM",1);
        if (v->online && v->channel) {
            snprintf(b,sizeof b,"CH %u",v->channel);
            label(p,93,25,b,1);
        }
        center(p,44,v->online?v->ip:"等待网络");
        break;
    case DEVICES:
        header(p,PHONE,"DEVICES",DEVICES);
        show_device(p,14,"BT",v->paired?v->phone:NULL,v->paired?"已连接":"未连接");
        show_device(p,30,v->dual?"L":"LR",v->speaker,
                    v->id && v->id[0]?"音箱 1":"未选择");
        show_device(p,46,"R",v->dual?v->right:NULL,v->dual?"音箱 2":"--");
        break;
    default:
        header(p,LIST_ICON,"MENU",MENU);
        center(p,18,"设备菜单");
        center(p,44,"长按进入");
        break;
    }
}
static void menu_screen(uint8_t *p,ui_state s)
{
    static const char *names[]={"蓝牙配对","音箱试听","重启设备","重新配网","返回"};
    static const enum icon icons[]={BLUETOOTH,SOUND,POWER,WIFI,RETURN};
    if (s.view==VERIFY) {
        header(p,ALERT,menu[s.item]==UI_RESET?"RESET WI-FI":"RESTART",-1);
#ifdef AIRBRIDGE_TUYA
        center(p,18,menu[s.item]==UI_RESET?"解绑并清网络":"保留设置重启");
#else
        center(p,18,menu[s.item]==UI_RESET?"Wi-Fi 配网":"保留设置重启");
#endif
        text(p,16,43,"取消");
        text(p,80,43,"确定");
        invert(p,s.accept?73:9,41,46,20);
        return;
    }
    for (int i=0;i<3;i++) {
        int k=(s.item+ITEMS+i-1)%ITEMS;
        icon(p,6,4+21*i,icons[k]);
        text(p,28,2+21*i,names[k]);
    }
    icon(p,110,25,ARROW);
    invert(p,0,21,128,20);
}

void screen_render(const screen_info *v, uint8_t pixels[1024])
{
    uint8_t *p=pixels;
    memset(p,0,1024);
    if (v->setup) { setup_screen(p,v); return; }
    if (v->held_ms>=140) {
        unsigned ms=v->held_ms;
        bool exit=ms>=BACK_MS, confirm=ms>=HOLD_MS && !exit;
        header(p,exit?RETURN:ARROW,exit?"BACK":confirm?"OK":"HOLD",-1);
        center(p,17,exit?"松开返回":confirm?"松开确认":"按住确认");
        center(p,34,exit?"已取消操作":confirm?"继续按住返回":"继续按住");
        unsigned w=ms>=BACK_MS?124:ms*124/BACK_MS;
        bar(p,2,55,w,6);
        bar(p,2,62,124,1);
        bar(p,2+124*HOLD_MS/BACK_MS,52,1,11);
        return;
    }
    if (v->ui.notice && v->now<v->ui.notice_until) {
        header(p,SOUND,"AIRBRIDGE",0);
        center(p,21,v->ui.notice==NO_TARGET?"请先选音箱":v->ui.notice==UNPLUG_PHONE?
               "先断开手机":v->ui.notice==OPEN_PAIRING?"蓝牙配对":"请先暂停");
        return;
    }
    if (v->ui.view==LIST || v->ui.view==VERIFY) menu_screen(p,v->ui);
    else if (v->ui.view==DELAY_HISTOGRAM) delay_histogram(p,&v->q);
    else if (v->ui.view==DETAIL) detail(p,v);
    else overview(p,v);
}
