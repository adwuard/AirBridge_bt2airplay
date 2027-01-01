// Export the same layout and OLED pages as the firmware, with example data.
#include <assert.h>
#include <stdio.h>
#include "controls.h"

static void emit(screen_info v)
{
    uint8_t pixels[1024];
    screen_render(&v,pixels);
    assert(fwrite(pixels,1,sizeof pixels,stdout)==sizeof pixels);
}

int main(void)
{
    emit((screen_info){.setup=true,.name="AB04"});
    screen_info v={.online=true,.ip="192.0.2.1",.rssi=-48,.channel=11,.id=""};
    v.ui.page=NETWORK;
    emit(v);
    v.ui=(ui_state){.page=MENU,.view=VERIFY,.item=3};
    emit(v);
    emit((screen_info){.setup=true});
    v.ui=(ui_state){0};
    v.id="000000000001"; v.speaker="卧室"; v.right="卧室 (2)"; v.dual=true;
    emit(v);
    v.pairing_s=120;
    emit(v);
    v.pairing_s=0; v.paired=true; v.phone="Phone";
    emit(v);
    v.live=v.sending=true; v.rate=44100; v.level=31880;
    v.q=(audio_quality){.delay={2620,340,135,60,40,5},
        .codec=2,.kbps=815,.rate=44100,.buffer_ms=1197,.sent=13638,.gaps=1};
    v.target_ms=1200;
    emit(v);
    // One example session. The 95th percentile is in the 4–8 ms bucket.
    v.q.sent=3200; v.q.pairs=1600; v.q.gaps=0;
    v.q.late_ms=36; v.q.pair_max_us=450; v.q.requests=3; v.q.resent=3;
    v.ui.page=QUALITY;
    emit(v);
    v.ui.view=DETAIL;
    emit(v);
    v.ui.view=DELAY_HISTOGRAM;
    emit(v);
}
