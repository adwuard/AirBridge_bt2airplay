#pragma once
#include "raop.h"
#include <stdatomic.h>

typedef struct {
    char id[13], name[80], ip[16];
    uint16_t port;
    bool alac;
} speaker_t;

extern atomic_bool online, connected, playing, pairing, active, pair_request, blocked;
enum preview_kind { NONE_QUEUED, TEST_TONE, CHANNELS };
extern atomic_int testing;
extern atomic_bool sending, previewing;
extern atomic_uint input_level, output_level;
extern atomic_uint revision, drops, underflows;
extern atomic_uint failures;
extern atomic_int wifi_rssi;
extern atomic_int last_result;
extern bool setup_mode;

// Retry only while the original live source and saved selection remain active.
// Temporary mDNS misses can follow a transport failure on the same Wi-Fi link.
static inline unsigned stream_retry_seconds(int result, unsigned attempt)
{
    if (result != -1 && result != -3 && result != -6) return 0;
    if (attempt < 4) return 1u << attempt;
    return attempt == 4 ? 15u : 30u;
}

void source_init(void);
void source_reset(void);
bool source_read(int16_t *out);
uint32_t source_rate(void);
unsigned source_buffer_ms(void);
void panel_start(void);
int lookup(const char *left, const char *right, speaker_t targets[2]);
bool set_wifi(const char *ssid, const char *password);
bool request_demo(enum preview_kind kind);
