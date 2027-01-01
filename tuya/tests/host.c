// A line-oriented, offline harness for the production C dispatcher. Only
// peripheral effects are substituted. One JSON request -> one DP snapshot.
#include "bridge.h"
#include "qos.h"
#include "analytics.h"
#include "bt_devices.h"
#include "binding.h"
#include "cJSON.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

atomic_bool online=true,connected,playing,pairing,active,pair_request,blocked;
atomic_bool sending,previewing;
atomic_int testing,last_result,wifi_rssi=-52;
atomic_uint revision;
raop_stats transport;
qos_meter audio_meter;
static destination stored;
static cJSON *reports;
static int scans, tests, writes, keys, n_speakers=12;
static unsigned n_phones=AB_BT_MAX;
static bool automatic=true, save_fail, fail_send, same_ip;
static bool rc, pending_key, fail_key;
static const char *key="";
static const char *last_id;
static char saved_id[13];
bool load_destination(nvs_handle_t s,destination *d) { (void)s; *d=stored; return stored.left.id[0]!=0; }
bool save_destination(nvs_handle_t s,const destination *d)
{
    (void)s;
    if (save_fail) return false;
    stored=*d; ++writes; return true;
}
int ab_scan(speaker_t *out)
{
    scans++;
    for (int i=0;i<n_speakers;i++) {
        snprintf(out[i].id,13,"AABBCCDD%04X",i);
        snprintf(out[i].ip,16,"192.0.2.%u",same_ip?1:i+1);
        snprintf(out[i].name,80,"卧室 \"%d\"",i);
        if (i==2) { memset(out[i].name,'"',79); out[i].name[79]=0; }
        if (i==3) strcpy(out[i].name,"Test\xf0\x9f");
    }
    return n_speakers;
}
unsigned ab_bt_list(ab_bt_entry *out)
{
    for (unsigned i=0;i<n_phones;i++) {
        snprintf(out[i].id,13,"BBAACCDD%04X",i);
        snprintf(out[i].name,64,"手机 %d",i);
        out[i].connected=(i==0 && connected);
    }
    return n_phones;
}
bool ab_bt_auto(void) { return automatic; }
bool ab_bt_set_auto(bool a) { automatic=a;return true; }
bool ab_bt_media_ready(void) { return rc && connected; }
ab_key_result ab_bt_media_press(ab_media_key k)
{
    static const char *const names[]={
        [AB_KEY_PREV]="prev",[AB_KEY_PLAY]="play",[AB_KEY_PAUSE]="pause",[AB_KEY_NEXT]="next"
    };
    assert(!pending_key && (unsigned)k<sizeof names/sizeof *names);
    if (!ab_bt_media_ready()) return AB_KEY_UNSUPPORTED;
    if (fail_key) return AB_KEY_FAILED;
    key=names[k]; pending_key=true; return AB_KEY_PENDING;
}
ab_key_result ab_bt_media_poll(void)
{
    assert(pending_key);
    pending_key=false; keys++;
    return AB_KEY_SENT;
}
bool ab_bt_command(const char *op,const char *id)
{
    if (!strcmp(op,"forget") && n_phones) n_phones--;
    strcpy(saved_id,id); last_id=saved_id; return true;
}
bool request_demo(enum preview_kind k)
{
    assert(k==CHANNELS); tests++; return true;
}
bool ab_report(unsigned id,const char *value)
{
    assert(id>=102 && id<=114 && strlen(value)<=255);
    if (fail_send) { fail_send=false; return false; }
    assert(!strstr(value,"AABBCCDD") && !strstr(value,"BBAACCDD") && !strstr(value,"192.0.2."));
    char key[8]; snprintf(key,sizeof key,"%u",id);
    cJSON *json=cJSON_ParseWithOpts(value,NULL,true);
    assert(json); cJSON_Delete(json);
    cJSON_AddStringToObject(reports,key,value);
    return true;
}
int main(void)
{
    char r[3],c[9],e[5];
    const uint8_t token[]="AY12345678prodxy";
    assert(!ab_decode_token(token,9,r,c,e));
    assert(!ab_decode_token(token,17,r,c,e));
    assert(ab_decode_token(token,10,r,c,e) && !strcmp(e,"pro"));
    assert(ab_decode_token(token,16,r,c,e) && !strcmp(e,"prod"));
    assert(!strcmp(r,"AY") && !strcmp(c,"12345678"));
    ab_dp_init(NULL);
    char line[512]; int64_t ms=0;
    while (fgets(line,sizeof line,stdin)) {
        line[strcspn(line,"\r\n")]=0;
        if (!strcmp(line,"!day")) {
            // Simulate continuous playback, varying RF, counters and alert bits.
            reports=cJSON_CreateObject();
            for (unsigned sec=0;sec<86400;sec++) {
                ms+=1000;
                wifi_rssi=-44-sec%19;
                audio_meter.value.sent+=250;
                audio_meter.value.delay[0]+=250;
                audio_meter.value.flags=sec%8;
                audio_meter.value.lost+=sec%2;
                analytics_tick(&audio_meter.value,true,100100+sec*100000u,ms);
                ab_dp_tick(ms,0);
                ab_dp_flush();
                if (sec<298) assert(!cJSON_GetObjectItem(reports,"103"));
            }
            printf("{\"updates\":%d}\n",cJSON_GetArraySize(reports));
            fflush(stdout); cJSON_Delete(reports);
            continue;
        }
        if (line[0]=='!') {
            if (playing) analytics_tick(&audio_meter.value,false,100100,ms);
            playing=!strcmp(line,"!playing"); previewing=!strcmp(line,"!preview");
            active=playing || previewing || !strcmp(line,"!busy"); sending=playing || previewing;
            audio_meter.value=playing ? (audio_quality){
                .session=2,.sync_rounds=20,.pair_max_us=23549,.busy=42,.pair_over_frame=2,
                .delay={6080,760,380,190,114,76},
                .codec=2,.rate=44100,.kbps=817,.buffer_ms=1234,.sent=7600,.lost=3,
                .requests=11,.resent=8,.gaps=1,.late_ms=20,.flags=7
            } : (audio_quality){0};
            if (playing) {
                analytics_tick(&audio_meter.value,true,100,ms-1000);
                analytics_tick(&audio_meter.value,true,100100,ms);
            }
            if (!strcmp(line,"!history")) {
                for (unsigned j=1;j<=13;j++) {
                    audio_quality q={.session=j*2+2,.codec=1,.rate=48000,.sent=j,
                        .buffer_ms=930,.requests=8,.resent=3,.gaps=6,.late_ms=30,.lost=2};
                    analytics_tick(&q,true,0,ms);
                    ms+=1000;
                    analytics_tick(&q,false,176400,ms);
                }
            }
            if (!strcmp(line,"!max")) {
                audio_meter.value=(audio_quality){.session=40,.rate=44100,.codec=2,.flags=7,
                    .buffer_ms=UINT32_MAX,.kbps=UINT32_MAX,.sent=UINT32_MAX,.lost=UINT32_MAX,
                    .requests=UINT32_MAX,.resent=UINT32_MAX,.gaps=UINT32_MAX,.late_ms=UINT32_MAX};
            }
            fail_key=!strcmp(line,"!keyfail");
            rc=playing || previewing || fail_key || !strcmp(line,"!rc");
            connected=rc || !strcmp(line,"!norc");
            same_ip=!strcmp(line,"!same");
            save_fail=strcmp(line,"!io")==0; fail_send=strcmp(line,"!retry")==0;
            online=strcmp(line,"!offline")!=0;
            n_speakers=!strcmp(line,"!empty")?0:12;
        } else ab_dp_receive(line);
        reports=cJSON_CreateObject();
        for (unsigned i=0;i<10;i++) { ab_dp_tick(ms+=20,0); ab_dp_flush(); }
        cJSON *out=cJSON_CreateObject();
        cJSON_AddItemToObject(out,"dps",reports);
        cJSON_AddNumberToObject(out,"scans",scans);
        cJSON_AddNumberToObject(out,"writes",writes);
        cJSON_AddNumberToObject(out,"tests",tests);
        cJSON_AddNumberToObject(out,"keys",keys);
        cJSON_AddStringToObject(out,"key",key);
        cJSON_AddBoolToObject(out,"stopped",blocked);
        cJSON_AddStringToObject(out,"picked",last_id?last_id:"");
        char *json=cJSON_PrintUnformatted(out); puts(json); fflush(stdout);
        cJSON_free(json); cJSON_Delete(out);
    }
    return 0;
}
