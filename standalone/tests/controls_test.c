#include "controls.h"
#include "status_led.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void press(unsigned duration, enum key_event expected)
{
    key_state k={0};
    assert(key_update(&k,true,10)==NONE);
    assert(key_update(&k,false,20)==NONE);
    assert(key_update(&k,true,100)==NONE);
    assert(key_update(&k,true,140)==NONE);
    assert(key_update(&k,true,100+duration)==NONE);
    assert(key_update(&k,false,100+duration)==NONE);
    enum key_event event=key_update(&k,false,140+duration);
    if (duration<HOLD_MS) {
        assert(event==NONE);
        event=key_update(&k,false,140+duration+DOUBLE_MS);
    }
    assert(event==expected);
    assert(key_update(&k,false,2000+duration)==NONE);
}

static void gestures(void)
{
    press(120,TAP);
    press(799,TAP);
    press(800,CONFIRM);
    press(2399,CONFIRM);
    press(2400,BACK);
    press(5000,BACK);
    press(8000,EXTENDED);
    key_state k={0};
    for (int t=0;t<1150;t+=20) {
        bool down=t<100 || (t>=240 && t<340);
        assert(key_update(&k,down,t)==(t==380?DOUBLE_TAP:NONE));
    }
    // A tap to cancel followed immediately by a hold must never act on the
    // preceding selection, even inside the double-tap window.
    k=(key_state){.immediate=true};
    ui_state s={.view=VERIFY,.item=3,.accept=true,.verify_until=8000};
    for (int t=0;t<1600;t+=20) {
        bool down=t<100 || (t>=200 && t<1300);
        enum key_event event=key_update(&k,down,t);
        assert(ui_update(&s,event,true,t)==UI_NONE);
    }
    assert(s.view==LIST && !s.accept);
    k=(key_state){.wait_release=true};
    for (int t=0;t<9500;t+=20) assert(key_update(&k,t<9000,t)==NONE);
    assert(!k.wait_release && !k.stable && !k.tap_deadline);
    s=(ui_state){0};
    for (int i=0;i<PAGE_COUNT;i++) {
        assert((int)s.page==i);
        assert(ui_update(&s,CONFIRM,true,1000)==UI_NONE);
        assert(s.view==(i==MENU?LIST:DETAIL));
        if (i==QUALITY) assert(ui_update(&s,CONFIRM,true,1500)==UI_NONE && s.view==DELAY_HISTOGRAM);
        assert(ui_update(&s,BACK,true,2000)==UI_NONE);
        assert(s.view==OVERVIEW && (int)s.page==i);
        assert(ui_update(&s,TAP,true,3000)==UI_NONE);
    }
    assert(s.page==NOW_PLAYING);
    assert(ui_update(&s,DOUBLE_TAP,true,4000)==UI_TEST);
    s.page=MENU;
    ui_update(&s,CONFIRM,true,4100);
    assert(ui_update(&s,CONFIRM,true,4200)==UI_PAIR);
    for (int i=0;i<5;i++) {
        s=(ui_state){.view=LIST,.page=MENU,.item=i};
        assert(ui_update(&s,TAP,true,5000)==UI_NONE && s.item==(unsigned)(i+1)%5);
    }
    for (unsigned i=2;i<=3;i++) {
        s=(ui_state){.view=LIST,.page=MENU,.item=i};
        assert(ui_update(&s,CONFIRM,true,6000)==UI_NONE && s.view==VERIFY && !s.accept);
        assert(ui_update(&s,CONFIRM,true,7000)==UI_NONE && s.view==LIST);
        ui_update(&s,CONFIRM,true,8000);
        ui_update(&s,TAP,true,9000);
        assert(ui_update(&s,EXTENDED,true,10000)==UI_NONE && s.view==LIST);
        ui_update(&s,CONFIRM,true,11000);
        ui_update(&s,TAP,true,12000);
        assert(ui_update(&s,CONFIRM,true,23000)==UI_NONE && s.view==LIST);
        ui_update(&s,CONFIRM,true,24000);
        ui_update(&s,TAP,true,25000);
        assert(ui_update(&s,CONFIRM,true,26000)==(i==2?UI_REBOOT:UI_RESET));
    }
    s=(ui_state){0};
    assert(ui_update(&s,TAP,false,0)==UI_PAIR);
    assert(ui_update(&s,DOUBLE_TAP,false,500)==UI_TEST);
    assert(ui_update(&s,BACK,false,1000)==UI_NONE);
    assert(ui_update(&s,EXTENDED,false,10000)==UI_NONE);
    assert(ui_update(&s,CONFIRM,false,15000)==UI_NONE);
    assert(ui_update(&s,EXTENDED,false,25000)==UI_NONE);
    assert(ui_update(&s,TAP,false,26000)==UI_NONE);
    assert(ui_update(&s,CONFIRM,false,27000)==UI_NONE);
    assert(ui_update(&s,EXTENDED,false,36000)==UI_NONE);
    assert(ui_update(&s,CONFIRM,false,37000)==UI_RESET);
}

static void quality(void)
{
    qos_meter m={0};
    audio_quality q={.session=2,.codec=2};
    qos_update(&m,q,UINT32_MAX-30,true,0);
    q.requests=1; q.pairs=100; q.pair_max_us=425;
    qos_update(&m,q,99969,true,1000);
    assert(m.value.kbps==800 && m.value.flags==Q_REQUEST);
    assert(m.value.pairs==100 && m.value.pair_max_us==425);
    q.lost=1; q.gaps=1;
    qos_update(&m,q,99969,true,1220);
    assert(m.value.flags==7);
    qos_update(&m,q,99969,false,6000);
    assert(m.value.flags==(Q_LOSS|Q_GAP) && !m.value.kbps);
    qos_update(&m,q,99969,false,6220);
    assert(!m.value.flags);
    q.lost++;
    qos_update(&m,q,99969,true,7000);
    q=(audio_quality){.session=4};
    qos_update(&m,q,0,true,7100);
    assert(!m.value.flags && !m.value.kbps);
    assert(!m.value.pairs && !m.value.pair_max_us);
    light_state v={.setup=true};
    assert(light_color(v,0)==0x100500 && !light_color(v,800));
    v=(light_state){0};
    assert(light_color(v,0)==0x08000e);
    v.wifi=true;
    assert(light_color(v,0)!=light_color(v,1300));
    v.pairing=true;
    assert(light_color(v,0)==0x00051a && !light_color(v,250));
    v.pairing=false; v.phone=true;
    assert(light_color(v,250)==0x000900);
    v.streaming=true;
    assert(light_color(v,0)==0x00110a && !light_color(v,180));
    v.alerts=Q_REQUEST;
    assert(light_color(v,0)==0x00110a);
    v.alerts|=Q_GAP;
    assert(light_color(v,0)==0x180900);
    v.alerts|=Q_LOSS;
    assert(light_color(v,0)==0x1d0000 && !light_color(v,150));
    assert(light_color(v,220)==0x1d0000 && !light_color(v,350));
    v.armed=true;
    assert(light_color(v,240)==0x160700);
}

static bool ink(const uint8_t *p,int x,int y,int w,int h)
{
    for (int i=x;i<x+w;i++) for (int j=y;j<y+h;j++)
        if (p[128*(j/8)+i] & (1u<<(j%8))) return true;
    return false;
}

static void session_detail(void)
{
    screen_info v={.ui={.page=QUALITY,.view=DETAIL},
        .q={.sent=UINT32_MAX,.lost=UINT32_MAX,.requests=UINT32_MAX,.resent=UINT32_MAX}};
    uint8_t p[1024];
    screen_render(&v,p);
    assert(!ink(p,91,17,37,18)); // Single speaker.
    assert(ink(p,91,39,37,7) && ink(p,91,50,37,7));
    v.dual=true;
    screen_render(&v,p);
    assert(ink(p,91,17,35,7) && ink(p,91,28,11,7));
    assert(!ink(p,103,28,25,7)); // No samples: "--", distinct from a valid zero.
    v.q.pairs=1;
    const struct { unsigned us; int width; } samples[]={
        {0,3},{440,5},{1000,5},{27200,6},{99950,5},{116000,5},{UINT32_MAX,5}
    };
    for (unsigned i=0;i<sizeof samples/sizeof *samples;i++) {
        v.q.pair_max_us=samples[i].us;
        screen_render(&v,p);
        assert(!ink(p,88,17,3,40));
        for (int y=17;y<=50;y+=11) for (int x=29;x<=83;x+=6) assert(ink(p,x,y,5,7));
        int end=91+6*samples[i].width;
        assert(ink(p,end-6,28,5,7) && !ink(p,end,28,128-end,7));
    }
}

int main(void)
{
    gestures();
    quality();
    session_detail();
    uint8_t pixels[1024], prev[1024]={0};
    screen_info v={.setup=true,.name="airbridge-1a2b",.key="abcde0123456789f",.code="M7Q2",
        .ip="192.0.2.1",.id="aabbccdd0022",.speaker="卧室",.right="Office",.phone="Phone"};
#ifdef AIRBRIDGE_TUYA
    v.name="AB04";
#else
    static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static const char hex[]="0123456789abcdef";
    for (unsigned i=0;i<sizeof(alphabet)-1;i++) {
        char key[17]={0},code[5]={0};
        memset(code,alphabet[i],4); memset(key,hex[i%16],16);
        screen_info a=v;
        a.key=key; a.code=code;
        screen_render(&a,pixels);
        for (int x=0;x<128;x+=8) assert(ink(pixels,x,32,8,16));
        for (int x=76;x<108;x+=8) {
            bool visible=false;
            for (int k=x;k<x+8;k++) visible|=pixels[k]!=255 || pixels[k+128]!=255;
            assert(visible);
        }
    }
#endif
    screen_render(&v,pixels);
    assert(ink(pixels,0,32,128,32));
    assert(fwrite(pixels,1,1024,stdout)==1024);
    v.setup=false; v.live=v.sending=v.paired=v.online=v.dual=true;
    v.level=18000; v.rate=44100; v.target_ms=1200; v.rssi=-55; v.channel=6;
    v.q=(audio_quality){.delay={2620,340,135,60,40,5},
        .codec=2,.kbps=810,.buffer_ms=1201,.sent=3200};
    for (int page=0;page<PAGE_COUNT;page++) {
        v.ui.page=page;
        screen_render(&v,pixels);
        assert(ink(pixels,0,0,128,12) && ink(pixels,0,15,128,25) && ink(pixels,0,44,128,20));
        assert(memcmp(pixels,prev,1024));
        memcpy(prev,pixels,1024);
        if (page==NOW_PLAYING) assert(fwrite(pixels,1,1024,stdout)==1024);
        if (page==NETWORK) assert(ink(pixels,25,44,80,16));
        v.key="private"; v.code="ABCD";
        screen_render(&v,pixels);
        assert(!memcmp(pixels,prev,1024));
        v.ui.view=page==MENU ? LIST : DETAIL;
        screen_render(&v,pixels);
        assert(memcmp(pixels,prev,1024));
        v.ui.view=OVERVIEW;
    }
    v.ui.page=QUALITY;
    v.ui.view=DELAY_HISTOGRAM;
    screen_render(&v,pixels);
    assert(ink(pixels,4,25,14,23) && ink(pixels,109,47,14,1));
    v.ui.view=OVERVIEW;
    v.held_ms=800;
    screen_render(&v,pixels);
    assert(ink(pixels,2,55,40,6) && !ink(pixels,60,55,60,6));
    v.held_ms=2399;
    screen_render(&v,pixels);
    assert(ink(pixels,110,55,10,6));
    v.ui.page=DEVICES; v.held_ms=0; v.speaker="🎧";
    screen_render(&v,pixels);
    assert(ink(pixels,23,30,97,16));
}
