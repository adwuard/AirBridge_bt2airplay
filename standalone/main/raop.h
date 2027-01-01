#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

#define RATE 44100
#define FRAMES 352
typedef struct {
    // Return false to drain and close, or cancel for immediate teardown.
    bool (*read)(void *ctx, int16_t *stereo);
    bool (*cancel)(void *ctx);
    void *ctx;
    bool unity_gain;  // Live Bluetooth only. Previews default to 1/4 and a 2 s fade.
    bool pair_preroll; // Send silence on the shared clock before consuming Bluetooth PCM.
} pcm_input;

// Single sender. The panel reads counters without blocking the RTP task.
typedef struct {
    atomic_uint generation, codec;
    atomic_uint sent, audio_bytes, busy, lost, requested, resent, late_ms;
    atomic_uint delay[6];
    atomic_uint pairs, pair_max_us, pair_over_frame, unmatched;
    atomic_uint sync_rounds, sync_retries, sync_misses, preroll;
    atomic_uint timing_left, timing_right;
    atomic_int last_errno;
} raop_stats;
extern raop_stats transport;

// Milliseconds after the scheduled RTP send, grouped by packet period.
static inline unsigned raop_delay_bucket(unsigned ms)
{
    return ms<2 ? 0 : ms<4 ? 1 : ms<8 ? 2 : ms<16 ? 3 : ms<32 ? 4 : 5;
}

// One classic, unencrypted RAOP receiver. Does not change the speaker's volume.
// 0: completed, positive: RTSP rejection, negative: local or transport error.
int raop_send(const char *ipv4, uint16_t port, pcm_input input);

// Two independent classic sessions driven by a shared PCM and RTP clock.
// No audio is read until both receivers have accepted RECORD.
// Use only if both speakers advertise ALAC. No persistent codec setting.
int raop_send_pair_alac(const char *left, uint16_t left_port,
                        const char *right, uint16_t right_port, pcm_input input);
int raop_send_pair(const char *left, uint16_t left_port,
                   const char *right, uint16_t right_port, pcm_input input);
