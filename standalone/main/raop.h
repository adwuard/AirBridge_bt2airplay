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
} pcm_input;

// Single sender. The panel reads counters without blocking the RTP task.
typedef struct {
    atomic_uint sent, busy, lost, requested, resent, late_ms;
    atomic_int last_errno;
} raop_stats;
extern raop_stats transport;

// One classic, unencrypted RAOP receiver. Does not change the speaker's volume.
// 0: completed, positive: RTSP rejection, negative: local or transport error.
int raop_send(const char *ipv4, uint16_t port, pcm_input input);

// Two independent classic sessions driven by a shared PCM and RTP clock.
// No audio is read until both receivers have accepted RECORD.
int raop_send_pair(const char *left, uint16_t left_port,
                   const char *right, uint16_t right_port, pcm_input input);
