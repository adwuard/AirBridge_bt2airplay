#pragma once

// Opt-in for a USB bench session. Never forward raw Tuya log text or payloads.
#include "dev_evt.h"
#include "esp_heap_caps.h"
#include <errno.h>
#include <stdlib.h>

static atomic_uint diag_phase, diag_last_return;
static const char *diag_name(unsigned i)
{
    // tuya_run_state_t is private to tuya_iot.c at the pinned Core revision.
    static const char *const stages[] = {
        "idle","start","load","endpoint-read","endpoint-update","token",
        "activation","network-check","reconnect","startup-update","mqtt-start",
        "mqtt-connecting","mqtt-retry","mqtt-loop","restart","unbind","reset","stop","exit"
    };
    return i < sizeof stages / sizeof *stages ? stages[i] : "unknown";
}

static void diag_log(const char *line)
{
    static const struct { const char *match, *name; int base; } codes[] = {
        {"mbedtls_ssl_handshake returned 0x","tls-handshake",16},
        {"mbedtls_ssl_get_verify_result failed, flag ","tls-verify",10},
        {"mbedtls_cert_parse_process Fail. 0x","cert-parse",16},
        {"mbedtls_ssl_setup Fail. 0x","tls-setup",16},
        {"tcp transporter connect failed,ret:-0x","transport",16},
        {"failed, errno ","connect-errno",10},
        {"MQTT connect fail:","mqtt-connect",10},
        {"MQTT init failed: Status = ","mqtt-init",10},
        {"tuya mqtt start error:","mqtt-start",10},
        {"mqtt token sign error:","mqtt-init-sign",10},
        {"tuya endpoint get error ","endpoint",10},
        {"DNS parser host ","dns-failed",0},
        {"mqtt client new fault","mqtt-client-alloc",0},
        {"malloc fail","alloc-failed",0},
        {"malloc error","alloc-failed",0},
        {"CA certificate not set","no-ca",0},
    };
    if (!line) return;
    int saved=errno;
    for (unsigned i=0;i<sizeof codes/sizeof *codes;i++) {
        const char *at=strstr(line,codes[i].match);
        if (!at) continue;
        at+=strlen(codes[i].match);
        long v=codes[i].base ? strtol(at,NULL,codes[i].base) : 0;
        printf("ABdiag %s code=%ld\n",codes[i].name,v);
        break;
    }
    errno=saved;
}

static void diag_network(DEV_EVT_E evt, DEV_ACTION_E action, void *ctx)
{
    (void)ctx;
    int saved=errno;
    const char *op=evt==DEV_EVT_DNS_LOOKUP?"dns":evt==DEV_EVT_TCP_CONNECT?"tcp":
                   evt==DEV_EVT_MQTT_CONNECT?"mqtt":NULL;
    if (op) printf("ABdiag %lu %s %s\n",(unsigned long)(esp_timer_get_time()/1000),
                   op,action==ACTION_BEFORE?"begin":"end");
    errno=saved;
}

static void diag_yield(tuya_iot_client_t *c)
{
    static unsigned last=255;
    static int last_rc;
    unsigned phase=c->nextstate;
    if (last!=phase) {
        diag_phase=last=phase;
        printf("ABdiag phase=%s\n",diag_name(phase));
    }
    int rc=tuya_iot_yield(c);
    diag_last_return=(unsigned)(esp_timer_get_time()/1000);
    if (rc && last_rc!=rc) printf("ABdiag yield rc=%d\n",rc);
    last_rc=rc;
}

static void diag_tick(int64_t now)
{
    static int64_t due;
    if (now<due) return;
    due=now+10000;
    printf("ABdiag phase=%s last_return_ms=%u wifi=%d mqtt=%d heap=%u max=%u\n",
           diag_name(diag_phase),(unsigned)now-diag_last_return,(int)online,(int)mqtt,
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
}
