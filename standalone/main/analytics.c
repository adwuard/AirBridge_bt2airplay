#include "analytics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#include "esp_random.h"
#else
#define EXT_RAM_BSS_ATTR
#define esp_random() ((uint32_t)rand())
#endif

enum { RECORDS=12, PER_PAGE=2, LIVE_LEN=48, ENTRY_LEN=72 };
typedef struct {
    audio_quality last;
    int64_t start, end;
    uint32_t id, payload, min_buffer;
    uint64_t bytes;
} session;
static EXT_RAM_BSS_ATTR session current;
static EXT_RAM_BSS_ATTR char archive[RECORDS][ENTRY_LEN+1];
static unsigned head, count;
static bool completed;

static void put16(uint8_t *p, uint32_t n)
{
    if (n>65535) n=65535;
    p[0]=n>>8;
    p[1]=n;
}

static void put32(uint8_t *p, uint32_t n)
{
    put16(p,n>>16);
    put16(p+2,n&65535);
}

static void encode(const uint8_t *p,unsigned len,char *out)
{
    static const char digits[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    for (unsigned i=0;i<len;i+=3) {
        unsigned word=(p[i]<<16) | (p[i+1]<<8) | p[i+2];
        for (int shift=18;shift>=0;shift-=6) *out++=digits[(word>>shift)&63];
    }
    *out=0;
}

static unsigned rate_code(unsigned hz)
{
    return hz==16000?1:hz==32000?2:hz==44100?3:hz==48000?4:0;
}

static void serialize(bool ended,char *out)
{
    const audio_quality *q=&current.last;
    uint8_t data[54]={0};
    uint64_t ms=current.end-current.start;
    uint32_t seconds=ms/1000>0xffffff?0xffffff:(uint32_t)(ms/1000);
    unsigned kbps=ms?(unsigned)((current.bytes*8+ms/2)/ms):0;
    uint64_t total=0;
    for (unsigned i=0;i<6;i++) total+=q->delay[i];
    data[0]=0x20 | (q->sync_rounds?1:0) | (total?2:0) | (ended?4:0);
    put32(data+1,current.id);
    data[5]=seconds>>16;
    put16(data+6,seconds&65535);
    put16(data+8,q->pair_max_us/10);
    put16(data+10,q->sync_rounds);
    put16(data+12,q->sync_misses);
    put16(data+14,q->unmatched);
    put16(data+16,q->pair_over_frame);
    put16(data+18,q->busy);
    put16(data+20,kbps);
    put16(data+22,current.min_buffer);
    // Quantize only on the wire. The device retains exact bucket counts.
    for (unsigned i=0;total && i<6;i++)
        put16(data+24+2*i,(q->delay[i]*65535ull+total/2)/total);
    if (ended) {
        put32(data+36,q->sent);
        put32(data+40,q->lost);
        put16(data+44,q->requests);
        put16(data+46,q->resent);
        put16(data+48,q->gaps);
        put16(data+50,q->late_ms);
        data[52]=q->codec;
        data[53]=rate_code(q->rate);
    }
    encode(data,ended?54:36,out);
#ifdef ESP_PLATFORM
    printf("QoS sec=%u delay=%u/%u/%u/%u/%u/%u avg=%u ended=%u\n",
           (unsigned)seconds,q->delay[0],q->delay[1],q->delay[2],q->delay[3],
           q->delay[4],q->delay[5],kbps,(unsigned)ended);
#endif
}

static void finish(void)
{
    if (current.last.sent && rate_code(current.last.rate) && current.last.codec) {
        serialize(true,archive[head]);
        head=(head+1)%RECORDS;
        if (count<RECORDS) count++;
        completed=true;
    }
    current.id=0;
}

void analytics_tick(const audio_quality *q,bool live,uint32_t payload,int64_t now_ms)
{
    if (current.id && current.last.session!=q->session) finish();
    if (!current.id) {
        if (!live || !q->codec || !rate_code(q->rate)) return;
        // A session that restarted before the next cloud tick can still
        // be retrieved via history. Never send its stats as the new stream.
        completed=false;
        memset(&current,0,sizeof current);
        current.id=esp_random();
        if (!current.id) current.id=1;
        current.start=now_ms;
        current.payload=payload; // exclude silence sent before the first BT read
        current.min_buffer=65535;
    }
    current.bytes+=(uint32_t)(payload-current.payload);
    current.payload=payload;
    current.end=now_ms;
    unsigned rate=current.last.rate, codec=current.last.codec;
    current.last=*q;
    if (!rate_code(q->rate)) current.last.rate=rate;
    if (!q->codec) current.last.codec=codec;
    if (!live) { finish(); return; }
    if (q->rate && q->buffer_ms<current.min_buffer) current.min_buffer=q->buffer_ms;
}

bool analytics_live(char out[49])
{
    if (!current.id) { *out=0; return false; }
    serialize(false,out);
    return true;
}

bool analytics_take_final(audio_quality *q,char out[49])
{
    if (!completed) return false;
    completed=false;
    *q=current.last;
    memcpy(out,archive[(head+RECORDS-1)%RECORDS],LIVE_LEN);
    out[LIVE_LEN]=0;
    return true;
}

void analytics_page(unsigned page,const char query[9],char out[256])
{
    unsigned used=snprintf(out,256,"{\"q\":\"%.8s\",\"result\":\"ok\",\"page\":%u,\"n\":%u,\"h\":[",query,page,count);
    for (unsigned j=0;j<PER_PAGE && page<RECORDS/PER_PAGE && page*PER_PAGE+j<count;j++) {
        unsigned pos=(head+RECORDS-1-page*PER_PAGE-j)%RECORDS;
        used+=snprintf(out+used,256-used,"%s\"%s\"",j?",":"",archive[pos]);
    }
    strcpy(out+used,"]}");
}
