// DP 101 is a request envelope. Execute on the control task, never on the
// A2DP, GATT or MQTT callbacks. Only the Tuya client task publishes reports.
#include "bridge.h"
#include "qos.h"
#include "analytics.h"
#include "bt_devices.h"
#include "cJSON.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_random.h"
#include "esp_attr.h"
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
#define LOCK() portENTER_CRITICAL(&lock)
#define UNLOCK() portEXIT_CRITICAL(&lock)
#else
// Tests call the same dispatcher synchronously.
#define LOCK() ((void)0)
#define UNLOCK() ((void)0)
#define esp_random() ((uint32_t)rand())
#define EXT_RAM_BSS_ATTR
#endif

typedef struct { char text[AB_DP_MAX+1]; } text;
typedef struct { char q[9]; const char *result; int page; } receipt;
typedef struct { char actual[13], handle[13]; } alias;
static nvs_handle_t storage;
static EXT_RAM_BSS_ATTR text incoming[5], report[13]; // 102..114
static unsigned head, tail, dirty;
static atomic_bool refresh, scanned;
static receipt recent[16];
static unsigned next_receipt;
static int64_t update_at, quality_at;
static audio_quality quality;
static char extension[49];
static bool quality_requested, was_streaming;
static unsigned pair_seconds;
static int rssi;
static EXT_RAM_BSS_ATTR speaker_t speakers[AB_SPEAKERS], discovered[AB_SPEAKERS];
static unsigned count, found;
static char scan_q[9], media_q[9];
static const char *media_ack;
// Expose boot-local opaque handles. MAC addresses, IPs and cloud credentials
// are never used as DP identifiers. Keep saved speakers even if offline.
static alias phones[AB_BT_MAX], rooms[AB_SPEAKERS+2];
static EXT_RAM_BSS_ATTR ab_bt_entry devices[AB_BT_MAX];
static unsigned paired;
static destination saved;

void ab_dp_init(nvs_handle_t store)
{
    storage=store;
    load_destination(storage,&saved);
    refresh=true;
}
void ab_dp_refresh(void) { refresh=true; }
void ab_dp_receive(const char *s)
{
    if (!s || !*s || strnlen(s,sizeof(text))>=sizeof(text)) return;
    LOCK();
    unsigned next=(tail+1)%5;
    if (next!=head) { strcpy(incoming[tail].text,s); tail=next; }
    UNLOCK();
}

static void stage(unsigned id,const char *v,bool force)
{
    unsigned i=id-102;
    LOCK();
    if (force || strcmp(v,report[i].text)) {
        strcpy(report[i].text,v);
        dirty |= 1u<<i;
    }
    UNLOCK();
}

void ab_dp_flush(void)
{
    // Copy and clear a pending slot before invoking Core. A simultaneous
    // main-loop update will mark it dirty again. Send the receipt last.
    static unsigned cursor=1;
    for (unsigned n=0;n<4;n++) {
        text value;
        unsigned i=0;
        LOCK();
        if (!dirty) { UNLOCK(); break; }
        for (unsigned k=0;k<12;k++) {
            unsigned bit=1+(cursor-1+k)%12;
            if (dirty & (1u<<bit)) { i=bit; cursor=1+bit%12; break; }
        }
        value=report[i];
        dirty &= ~(1u<<i);
        UNLOCK();
        if (!ab_report(i+102,value.text)) {
            LOCK(); dirty |= 1u<<i; UNLOCK();
            break;
        }
    }
}

static bool has_hex(const char *s,unsigned len)
{
    if (!s || strlen(s)!=len) return false;
    for (unsigned i=0;i<len;i++) if (!isxdigit((unsigned char)s[i])) return false;
    return true;
}
static const char *handle(alias *table,unsigned n,const char *id)
{
    if (!*id) return "";
    for (unsigned i=0;i<n;i++) if (!strcmp(table[i].actual,id)) return table[i].handle;
    for (unsigned i=0;i<n;i++) if (!table[i].actual[0]) {
        strcpy(table[i].actual,id);
        snprintf(table[i].handle,13,"%08X%04X",(unsigned)esp_random(),(unsigned)esp_random()&65535);
        return table[i].handle;
    }
    return "";
}
static void prune(void)
{
    for (unsigned i=0;i<AB_BT_MAX;i++) {
        bool keep=false;
        for (unsigned k=0;k<paired;k++) keep |= !strcmp(phones[i].actual,devices[k].id);
        if (!keep) phones[i].actual[0]=0;
    }
    for (unsigned i=0;i<AB_SPEAKERS+2;i++) {
        char *id=rooms[i].actual;
        bool keep=!strcmp(id,saved.left.id)||!strcmp(id,saved.right.id);
        for (unsigned k=0;k<count;k++) keep |= !strcmp(id,speakers[k].id);
        if (!keep) *id=0;
    }
}
static const char *room_id(const char *id) { return handle(rooms,AB_SPEAKERS+2,id); }
static const char *phone_id(const char *id) { return handle(phones,AB_BT_MAX,id); }

// mDNS labels and Bluetooth names are untrusted. Limit in bytes, preserve
// complete UTF-8 code points and escape the two JSON metacharacters.
static void label(char out[89],const char *name)
{
    const unsigned char *s=(const unsigned char *)name;
    unsigned n=0;
    while (*s && n<88) {
        if (*s<32 || *s==127) { s++; continue; }
        if (*s<128) {
            if (*s=='"' || *s=='\\') {
                if (n+2>88) break;
                out[n++]='\\';
            }
            out[n++]=*s++; continue;
        }
        unsigned len=*s<194?0:*s<224?2:*s<240?3:*s<=244?4:0;
        if (!len || n+len>88) break;
        if ((*s==224 && s[1]<160)||(*s==237 && s[1]>=160)||
            (*s==240 && s[1]<144)||(*s==244 && s[1]>=144)) break;
        unsigned i=1;
        while (i<len && (s[i]&192)==128) i++;
        if (i!=len) break;
        memcpy(out+n,s,len); n+=len; s+=len;
    }
    out[n]=0;
}
static void pages(bool bt,bool force)
{
    for (unsigned i=0;i<(bt?AB_BT_MAX:AB_SPEAKERS);i+=2) {
        text page={"["};
        for (unsigned k=i;k<i+2 && k<(bt?paired:count);k++) {
            char name[89];
            label(name,bt?devices[k].name:speakers[k].name);
            const char *id=bt?phone_id(devices[k].id):room_id(speakers[k].id);
            const char *flag=bt?(devices[k].connected?",true":",false"):"";
            size_t off=strlen(page.text);
            snprintf(page.text+off,sizeof page.text-off,"%s[\"%s\",\"%s\"%s]",k==i?"":",",id,name,flag);
        }
        strcat(page.text,"]");
        stage((bt?104:108)+i/2,page.text,force);
    }
}
static void snapshot(int64_t now,unsigned seconds,bool force,bool send_rooms)
{
    // Local counters and the LED remain responsive. Only freeze a new cloud
    // snapshot at session boundaries, on explicit request or after 5 minutes.
    audio_quality current=audio_meter.value;
    bool stream=sending;
    bool manual=quality_requested;
    quality_requested=false;
    bool final=analytics_take_final(&current,extension);
    if (final || force || manual || stream!=was_streaming ||
        (stream && (now>=quality_at || current.session!=quality.session))) {
        bool same=current.session==quality.session;
        current.flags=(current.lost>(same?quality.lost:0) ? Q_LOSS : 0) |
                      (current.gaps>(same?quality.gaps:0) ? Q_GAP : 0) |
                      (current.requests>(same?quality.requests:0) ? Q_REQUEST : 0);
        quality=current;
        if (!final) analytics_live(extension);
        rssi=wifi_rssi;
        quality_at=now+300000;
        was_streaming=stream;
    }
    // Let the phone run the countdown. No 120 one-second DP writes.
    if (pair_request) seconds=120;
    if (force || manual || !seconds || !pair_seconds) pair_seconds=seconds;
    paired=ab_bt_list(devices);
    prune();
    char l[89],r[89]; text v;
    label(l,saved.left.name); label(r,saved.right.name);
    snprintf(v.text,sizeof v.text,"[\"%s\",\"%s\"]",l,r);
    stage(114,v.text,force);
    const char *bt=playing?"playing":connected?"connected":(pairing||pair_request)?"pairing":"idle";
    const char *audio=active?(!sending?"connecting":previewing?"testing":"streaming"):
                      last_result && last_result!=-2?"error":"idle";
    int n=snprintf(v.text,sizeof v.text,
        "{\"bt\":\"%s\",\"audio\":\"%s\",\"auto\":%s,\"left\":\"%s\",\"right\":\"%s\","
        "\"code\":%d,\"rssi\":%d,\"lost\":%u,\"pair\":%u,\"rc\":%s}",
        bt,audio,ab_bt_auto()?"true":"false",room_id(saved.left.id),room_id(saved.right.id),
        (int)last_result,rssi,quality.lost,pair_seconds,
        ab_bt_media_ready()?"true":"false");
    if (n>0 && n<(int)sizeof v.text) {
        // The basic state stays valid even if an unusually large collection
        // of counters would exceed the product's 255-byte DP limit.
        size_t spare=sizeof v.text-(n-1);
        int extra=snprintf(v.text+n-1,spare,",\"q\":[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u]}",
            quality.codec,quality.rate,quality.kbps,quality.buffer_ms,quality.sent,
            quality.requests,quality.resent,quality.gaps,quality.late_ms,quality.flags);
        if (extra<0 || (size_t)extra>=spare) { v.text[n-1]='}'; v.text[n]=0; }
        else if (*extension) {
            size_t end=(size_t)(n-1)+extra-1;
            if (sizeof v.text-end>=sizeof ",\"x\":\"\"}"+48)
                snprintf(v.text+end,sizeof v.text-end,",\"x\":\"%s\"}",extension);
        }
        stage(103,v.text,force || manual || final);
    }
    pages(true,force);
    if (force || send_rooms) pages(false,true);
}

static void acknowledge(const char *q,const char *result,bool remember,int page)
{
    char response[256];
    if (remember) {
        receipt *slot=&recent[next_receipt++%16];
        strcpy(slot->q,q);
        slot->result=result;
        slot->page=page;
    }
    if (page>=0) analytics_page((unsigned)page,q,response);
    else snprintf(response,sizeof response,"{\"q\":\"%s\",\"result\":\"%s\"}",q,result);
    stage(102,response,true);
}
static void scan_task(void *unused)
{
    (void)unused;
    int n=ab_scan(discovered);
    found=n>0 && n<=AB_SPEAKERS?(unsigned)n:0;
    scanned=true;
#ifdef ESP_PLATFORM
    vTaskDelete(NULL);
#endif
}
static const speaker_t *find_speaker(const char *id)
{
    const speaker_t *found_one=NULL;
    for (unsigned i=0;i<count;i++) if (!strcmp(room_id(speakers[i].id),id)) {
        if (found_one) return NULL;
        found_one=&speakers[i];
    }
    return found_one;
}
static const char *field(cJSON *o,const char *name)
{
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o,name));
}
static const char *route(cJSON *o)
{
    const char *l=field(o,"left"), *r=field(o,"right");
    if (!has_hex(l,12) || !r || (*r && !has_hex(r,12)) || !strcmp(l,r)) return "invalid";
    const speaker_t *a=find_speaker(l), *b=*r?find_speaker(r):NULL;
    if (!a || (*r && !b)) return "not_found";
    if (b && !strcmp(a->ip,b->ip)) return "invalid";
    destination d={0};
    strcpy(d.left.name,a->name); strcpy(d.left.id,a->id);
    if (b) { strcpy(d.right.name,b->name); strcpy(d.right.id,b->id); }
    if (!save_destination(storage,&d)) return "failed";
    saved=d;
    return "ok";
}
static const char *media_result(ab_key_result result)
{
    if (result==AB_KEY_PENDING) return NULL;
    if (result==AB_KEY_UNSUPPORTED) return "unsupported";
    return result==AB_KEY_SENT?"ok":"failed";
}
static const char *dispatch(cJSON *o,const char *q)
{
    const char *op=field(o,"op");
    if (!op) return "invalid";
    if (!strcmp(op,"refresh")) {
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o,"quality"))) quality_requested=true;
        else refresh=true;
        return "ok";
    }
    if (!online) return "offline";
    if (!strcmp(op,"stop")) {
        blocked=true; testing=NONE_QUEUED; revision++;
        return "ok";
    }
    // Media keys control the phone even while forwarding audio. A2DP events,
    // not command acknowledgements, drive the reported playback state.
    static const struct { const char *op; ab_media_key key; } media[]={
        {"prev",AB_KEY_PREV},{"play",AB_KEY_PLAY},{"pause",AB_KEY_PAUSE},{"next",AB_KEY_NEXT}
    };
    for (unsigned i=0;i<sizeof media/sizeof *media;i++) if (!strcmp(op,media[i].op)) {
        if (testing || previewing || *scan_q) return "busy";
        const char *result=media_result(ab_bt_media_press(media[i].key));
        if (!result) strcpy(media_q,q);
        return result;
    }
    if (!strcmp(op,"auto")) {
        cJSON *v=cJSON_GetObjectItemCaseSensitive(o,"on");
        if (!cJSON_IsBool(v)) return "invalid";
        return ab_bt_set_auto(cJSON_IsTrue(v))?"ok":"failed";
    }
    if (!strcmp(op,"connect") || !strcmp(op,"disconnect") ||
        !strcmp(op,"forget") || !strcmp(op,"prefer")) {
        const char *id=field(o,"id");
        if (!has_hex(id,12)) return "invalid";
        for (unsigned i=0;i<paired;i++) if (!strcmp(phone_id(devices[i].id),id))
            return ab_bt_command(op,devices[i].id)?"ok":"busy";
        return "not_found";
    }
    if (active || playing || testing || *scan_q) return "busy";
    if (!strcmp(op,"pair")) {
        if (connected || paired>=AB_BT_MAX) return "busy";
        pair_request=true; return "ok";
    }
    if (!strcmp(op,"scan")) {
        strcpy(scan_q,q);
#ifdef ESP_PLATFORM
        if (xTaskCreate(scan_task,"speaker_scan",6144,NULL,3,NULL)!=pdPASS) {
            *scan_q=0; return "failed";
        }
#else
        scan_task(NULL);
#endif
        return NULL;
    }
    if (!strcmp(op,"route")) return route(o);
    if (!strcmp(op,"swap")) {
        if (!saved.right.id[0]) return "empty";
        destination d={.left=saved.right,.right=saved.left};
        if (!save_destination(storage,&d)) return "failed";
        saved=d; return "ok";
    }
    if (!strcmp(op,"channels")) return request_demo(CHANNELS)?"ok":"failed";
    return "invalid";
}

void ab_dp_tick(int64_t now,unsigned seconds)
{
    // A failed in-flight report may restore an older receipt while a key is
    // down. Never delay RELEASE behind the cloud's retry queue.
    if (*media_q && !media_ack) media_ack=media_result(ab_bt_media_poll());
    LOCK();
    bool waiting=(dirty&1u)!=0;
    text cmd={0};
    if (!waiting && !scanned && !*media_q && head!=tail) { cmd=incoming[head]; head=(head+1)%5; }
    UNLOCK();
    if (waiting) return;
    const char *result=NULL;
    char q[9]={0};
    int page=-1;
    bool ready=atomic_exchange(&scanned,false),remember=true;
    if (*media_q) {
        if (!media_ack) return;
        result=media_ack; media_ack=NULL;
        strcpy(q,media_q); *media_q=0;
    } else if (ready) {
        count=found;
        memcpy(speakers,discovered,count*sizeof *speakers);
        strcpy(q,scan_q); *scan_q=0;
        result=count?"ok":"empty";
    } else if (*cmd.text) {
        // Requests have only ASCII keys, opcodes and handles. No escape
        // sequences are required; in particular, reject embedded NUL escapes.
        // Flat commands only. Bound parser stack usage even for short inputs.
        const char *start=strchr(cmd.text,'{');
        if (!start || strchr(start+1,'{') || strpbrk(cmd.text,"\\[")) return;
        cJSON *obj=cJSON_ParseWithOpts(cmd.text,NULL,true);
        const char *id=field(obj,"q");
        if (cJSON_IsObject(obj) && has_hex(id,8)) {
            strcpy(q,id);
            if (strcmp(q,scan_q)) {
                for (unsigned k=0;k<16;k++) if (!strcmp(recent[k].q,q)) {
                    result=recent[k].result; page=recent[k].page; remember=false; break;
                }
                const char *op=field(obj,"op");
                if (!result && op && !strcmp(op,"history")) {
                    cJSON *v=cJSON_GetObjectItemCaseSensitive(obj,"page");
                    result="invalid";
                    if (cJSON_IsNumber(v) && v->valueint>=0 && v->valueint<6 &&
                        v->valuedouble==v->valueint) {
                        page=v->valueint;
                        result="ok";
                    }
                } else if (!result) result=dispatch(obj,q);
            }
        }
        cJSON_Delete(obj);
    }
    bool force=atomic_exchange(&refresh,false);
    if (result || force || now>=update_at) {
        snapshot(now,seconds,force,ready);
        update_at=now+1000;
    }
    if (result) acknowledge(q,result,remember,page);
}
