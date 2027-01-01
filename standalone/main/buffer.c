#include "direct.h"
#include "buffer.h"
#include <string.h>

// One producer (Bluedroid PCM callback), one consumer (RAOP task).
// All cursors count stereo frames and wrap modulo 2^32.
typedef int16_t frame[2];
static frame *ring;
static atomic_uint producer, consumer, hz, peak;
static atomic_uint first_frame;
static atomic_bool mono;

// Only rebuffering can add headroom without stretching the audio clock.
#define REFILL_STEP_MS 400u
#define MAX_TARGET_MS 2000u
static atomic_uint target_ms = TARGET_MS;
static unsigned refill_wait;  // silent output frames, bounded even during long stalls

_Static_assert((CAP & (CAP - 1)) == 0, "Ring size must be a power of two");
_Static_assert((PAGE_FRAMES & (PAGE_FRAMES - 1)) == 0 && CAP >= 2 * PAGE_FRAMES,
               "Each page must divide the ring");
_Static_assert(PAGE_FRAMES > (FRAMES * 48030u / RATE) + 2, "Packet crosses at most one page");

// Internal DRAM. The sender reads one page while the other holds the next
// contiguous window. Refresh the retired page at a boundary, not per sample.
static frame pages[2][PAGE_FRAMES];
static unsigned cached_end, phase;
static unsigned preroll_frames, drift_ceiling;
static bool primed, recovering;
static frame last;

void buffer_init(int16_t (*frames)[2]) { ring = frames; }
void buffer_format(unsigned rate, bool single) { mono = single; hz = rate; }
void buffer_mark_start(void) { first_frame = producer; }

// Peak amplitude only, never retain or log any individual samples.
unsigned pcm_peak(const uint8_t *samples, uint32_t bytes)
{
    int max = 0;
    for (uint32_t i = 0; i + 1 < bytes; i += 2) {
        int16_t v;
        memcpy(&v, samples + i, sizeof(v));
        int level = v < 0 ? -(int)v : v;
        if (level > max) max = level;
    }
    return max;
}

unsigned source_take_peak(void) { return atomic_exchange(&peak, 0); }

void buffer_write(const uint8_t *buf, uint32_t len)
{
    if (!playing || !hz) return;
    unsigned amplitude = pcm_peak(buf, len);
    if (amplitude > peak) peak = amplitude;
    bool single = mono;
    unsigned n = len / (single ? 2 : 4), p = producer;
    if (n > CAP - (p - consumer)) { drops++; return; }
    if (!single) {
        unsigned pos = p & (CAP-1), first = CAP - pos;
        if (first > n) first = n;
        memcpy(ring + pos, buf, first * sizeof(frame));
        if (n > first) memcpy(ring, buf + first * sizeof(frame), (n-first) * sizeof(frame));
    } else {
        for (unsigned i = 0; i < n; i++) {
            int16_t *f = ring[(p+i) & (CAP-1)];
            memcpy(f, buf + 2*i, 2);
            f[1] = f[0];
        }
    }
    producer = p + n;
}

uint32_t source_rate(void) { return hz; }
unsigned source_frames(void) { return producer; }
unsigned source_target_ms(void) { return target_ms; }

unsigned source_buffer_ms(void)
{
    unsigned rate = hz, r = consumer, queued = producer - r;
    return rate && queued <= CAP ? queued * 1000u / rate : 0;
}

static void start_at(unsigned pos)
{
    consumer = pos;
    target_ms = TARGET_MS;
    preroll_frames = drift_ceiling = 0;
    phase = 0;
    primed = recovering = false;
    last[0] = last[1] = 0;
}

void source_reset(void) { start_at(producer); }

void source_begin(void)
{
    // Preserve PCM received before the sender task noticed STARTED. Do not
    // rewind over any audio already consumed on a previous connection.
    unsigned pos = first_frame, r = consumer;
    start_at(pos - r <= producer - r ? pos : r);
}

void source_pair_preroll(unsigned packets)
{
    if (primed || recovering) return;
    if (packets > 252) packets = 252;
    // The silent packets use the RTP clock; the ring uses the SBC clock.
    preroll_frames = (unsigned)((uint64_t)packets * FRAMES * source_rate() / RATE);
}

static inline frame *page_at(unsigned cursor)
{
    return &pages[(cursor / PAGE_FRAMES) & 1][cursor & (PAGE_FRAMES - 1)];
}

static void prefetch(unsigned r, unsigned queued)
{
    // The page boundaries also align with the PSRAM ring boundary.
    unsigned limit = 2 * PAGE_FRAMES - (r & (PAGE_FRAMES - 1));
    if (limit > queued) limit = queued;
    while (cached_end - r < limit) {
        unsigned n = PAGE_FRAMES - (cached_end & (PAGE_FRAMES - 1));
        unsigned left = limit - (cached_end - r);
        if (n > left) n = left;
        memcpy(page_at(cached_end), ring + (cached_end & (CAP - 1)), n * sizeof(frame));
        cached_end += n;
    }
}

// On a discontinuity blend the previous output into the next packet over ~8 ms.
static void transition(int16_t *out)
{
    for (int i = 0; i < FRAMES; ++i) {
        for (int c = 0; c < 2; ++c) {
            int32_t value = last[c] * (FRAMES-1-i) + out[2*i+c] * i;
            out[2*i+c] = (int16_t)(value / (FRAMES-1));
        }
    }
}

static unsigned refill_target(unsigned rate, unsigned queued)
{
    unsigned goal = target_ms;
    if (recovering) {
        // A burst that catches up in 250 ms can restart at the original
        // watermark. After two seconds, slow input gets the same escape.
        // Use the achieved depth as the clock reference in either case.
        const unsigned max_wait = MAX_TARGET_MS * RATE / 1000u;
        if (refill_wait < max_wait) refill_wait += FRAMES;
        if (refill_wait <= RATE / 4u || refill_wait >= max_wait) {
            unsigned available = queued * 1000u / rate;
            if (available >= TARGET_MS && available < goal)
                target_ms = goal = available;
        }
    }
    return rate * goal / 1000u;
}

bool source_read(int16_t *out)
{
    unsigned rate = hz, r = consumer, queued = producer - r;
    bool drain = !playing;
    if (!rate || (drain && !queued)) return false;
    unsigned target = drain ? 0 : refill_target(rate, queued);
    if (!drain && !primed && queued < target) {
        memset(out, 0, FRAMES * sizeof(frame));
        return true;
    }
    // Allow for PCM received while both receivers were synchronizing. Add
    // this only once to each limit, never to the initial fill requirement.
    bool trim = !drain && queued > 2 * target + preroll_frames;
    bool blend = recovering || (trim && primed);
    if (trim) {
        unsigned keep = target + preroll_frames;
        r += queued - keep;
        queued = keep;
        drops++;
    }
    if (!primed || trim) {
        cached_end = r;
        // Do not speed up to shed preroll or slow down to rebuild it.
        drift_ceiling = preroll_frames ? queued : target;
    }
    // A refill consumes no PCM. Keep the fractional input position intact.
    if (trim) phase = 0;
    unsigned step = drain ? rate : queued > drift_ceiling + 2500 ? rate + 30 :
                    queued + 2500 < target ? rate - 30 : rate;
    if (!drain && queued < (phase + step * FRAMES) / RATE + 2) {
        underflows++;
        preroll_frames = 0; // No startup backlog survives a real underrun.
        unsigned next = target_ms + REFILL_STEP_MS;
        target_ms = next < MAX_TARGET_MS ? next : MAX_TARGET_MS;
        refill_wait = 0;
        primed = false;
        recovering = true;
        memset(out, 0, FRAMES * sizeof(frame));
        transition(out);
        last[0] = last[1] = 0;
        return true;
    }
    prefetch(r, queued);
    unsigned end = r + queued;
    for (unsigned i = 0; i < FRAMES; i++) {
        if (drain && r == end) {
            memset(out + i*2, 0, (FRAMES-i)*sizeof(frame));
            break;
        }
        const int16_t *a = *page_at(r), *b = r+1 == end ? a : *page_at(r+1);
        for (int c = 0; c < 2; c++) {
            out[2*i+c] = (int16_t)((a[c] * (RATE-(int)phase) + b[c] * (int)phase) / RATE);
        }
        phase += step;
        unsigned advance = phase / RATE;
        r += advance > end-r ? end-r : advance;
        phase %= RATE;
    }
    consumer = r;
    if (blend) transition(out);
    memcpy(last, out + 2*(FRAMES-1), sizeof(last));
    primed = true;
    recovering = false;
    return true;
}
