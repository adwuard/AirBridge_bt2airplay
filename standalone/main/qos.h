#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { Q_LOSS=1, Q_GAP=2, Q_REQUEST=4 };
typedef struct {
    unsigned codec, rate, kbps, buffer_ms, sent, lost, requests, resent, gaps, late_ms;
    unsigned pair_max_us, pairs; // Same-frame send completions, not speaker playout.
    unsigned sync_rounds, sync_misses, unmatched, pair_over_frame, busy;
    unsigned flags, session;
    unsigned delay[6]; // Successful original packets by local send lateness.
} audio_quality;
typedef struct {
    audio_quality value;
    uint32_t bytes;
    int64_t sample_ms, loss_until, gap_until, request_until;
    bool streaming;
} qos_meter;

// Called by the control loop. Packet counters reset at each RAOP session,
// payload bytes wrap at 32 bits and timestamps are monotonic milliseconds.
static inline void qos_update(qos_meter *m, audio_quality v, uint32_t bytes, bool streaming, int64_t now)
{
    if (m->value.session != v.session) {
        *m = (qos_meter){.value.session=v.session, .sample_ms=now, .streaming=streaming, .bytes=bytes};
    }
    if (v.lost > m->value.lost) m->loss_until=now+5000;
    if (v.gaps > m->value.gaps) m->gap_until=now+5000;
    if (v.requests > m->value.requests) m->request_until=now+5000;
    v.flags = (now<m->loss_until ? Q_LOSS : 0) | (now<m->gap_until ? Q_GAP : 0) |
              (now<m->request_until ? Q_REQUEST : 0);
    int64_t elapsed=now-m->sample_ms;
    if (!streaming || !m->streaming) {
        m->bytes=bytes;
        m->sample_ms=now;
        v.kbps=0;
    } else if (elapsed >= 1000) {
        uint32_t delta=bytes-m->bytes;
        v.kbps=(unsigned)(((uint64_t)delta*8 + elapsed/2) / elapsed);
        m->bytes=bytes;
        m->sample_ms=now;
    } else v.kbps=m->value.kbps;
    m->streaming=streaming;
    m->value=v;
}

// Main control task only. Cloud publishes a serialized, bounded snapshot.
extern qos_meter audio_meter;
