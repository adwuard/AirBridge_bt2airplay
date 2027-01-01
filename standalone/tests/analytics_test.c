#include "analytics.h"
#include "raop.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char digit[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static void decode(const char *s,unsigned len,uint8_t out[54])
{
    for (unsigned i=0;i<len;i+=3) {
        unsigned v=0;
        for (unsigned j=0;j<4;j++) {
            const char *p=strchr(digit,*s++);
            assert(p && *p);
            v=(v<<6)+(p-digit);
        }
        out[i]=v>>16; out[i+1]=v>>8; out[i+2]=v;
    }
}
static unsigned read16(uint8_t *p) { return (p[0]<<8)|p[1]; }
int main(void)
{
    char live[49], page[256];
    uint8_t data[54];
    unsigned bounds[]={0,1,2,3,4,7,8,15,16,31,32,UINT32_MAX};
    for (unsigned i=0;i<12;i++) assert(raop_delay_bucket(bounds[i])==i/2);
    audio_quality q={.session=2,.codec=2,.rate=44100,.sent=1,.sync_rounds=2,
        .buffer_ms=1500,.unmatched=80000,.pair_max_us=40022};
    analytics_tick(&q,false,0,0);
    analytics_page(0,"12345678",page);
    assert(strstr(page,"\"n\":0,\"h\":[]"));
    assert(!analytics_live(live));
    uint32_t bytes=UINT32_MAX-100;
    analytics_tick(&q,true,bytes,0);
    assert(analytics_live(live) && strlen(live)==48);
    decode(live,36,data);
    assert(data[0]==0x21 && !read16(data+20));
    assert(read16(data+14)==65535 && read16(data+8)==4002);
    for (unsigned i=1;i<=60;i++) {
        q.buffer_ms=1500-i;
        q.delay[i%6]++;
        q.sent++;
        bytes+=16000;
        analytics_tick(&q,true,bytes,i*160);
    }
    assert(analytics_live(live));
    decode(live,36,data);
    assert(data[0]==0x23 && read16(data+20)==800 && read16(data+22)==1440);
    for (unsigned i=24;i<36;i+=2) assert(read16(data+i)==10923);
    q.codec=q.rate=0;
    analytics_tick(&q,false,bytes,9600);
    assert(!analytics_live(live));
    analytics_tick(&q,false,bytes,9700);
    audio_quality final;
    assert(analytics_take_final(&final,live));
    assert(!analytics_take_final(&final,live));
    assert(final.rate==44100 && final.codec==2);
    analytics_page(0,"12345678",page);
    const char *entry=strstr(page,"\"n\":1,\"h\":[\"");
    assert(entry);
    assert(!strncmp(strchr(entry,'[')+2,live,48));
    decode(strchr(entry,'[')+2,54,data);
    assert(data[0]==0x27 && data[52]==2 && data[53]==3);
    for (unsigned i=24;i<36;i+=2) assert(read16(data+i)==10923);
    assert(read16(data+20)==800);
    q=(audio_quality){.codec=1,.rate=48000,.session=2};
    for (unsigned i=0;i<15;i++) {
        q.session+=2; q.sent=100+i;
        analytics_tick(&q,true,0,10000+i*2000);
    }
    analytics_tick(&q,false,0,41000);
    for (unsigned i=0;i<6;i++) {
        analytics_page(i,"12345678",page);
        assert(strlen(page)<=255 && strstr(page,"\"n\":12"));
        decode(strchr(page,'[')+2,54,data);
        assert(data[0]==0x24 && data[39]==114-i*2 && data[53]==4);
    }
    puts("Session summaries, byte rollover, delay buckets and retention OK");
}
