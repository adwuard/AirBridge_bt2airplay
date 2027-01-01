#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "direct.h"
#include "buffer.h"
#include "sbc_format.h"

atomic_bool playing;
atomic_uint drops, underflows;
static int16_t storage[CAP][2], incoming[CAP][2], output[2*FRAMES];

static void begin(unsigned rate, bool single)
{
    source_reset();
    buffer_format(rate, single);
    playing = true;
    drops = underflows = 0;
}

static void push(unsigned frames)
{
    assert(frames <= CAP);
    buffer_write((uint8_t *)incoming, frames * 4);
}

static int sample(unsigned i) { return (int)(i % 50003) - 25001; }

static void feed(unsigned start, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        incoming[i][0] = sample(start+i);
        incoming[i][1] = -incoming[i][0];
    }
    push(count);
}

static void check_packet(unsigned rate, unsigned packet, unsigned start)
{
    assert(source_read(output));
    for (int i = 0; i < FRAMES; ++i) {
        uint64_t pos = ((uint64_t)packet*FRAMES+i)*rate;
        unsigned index = start + pos / RATE;
        int fraction = pos % RATE;
        int expected = (sample(index)*(RATE-fraction) + sample(index+1)*fraction)/RATE;
        assert(output[2*i] == expected && output[2*i+1] == -expected);
    }
}

// Traverse page boundaries and the PSRAM wrap repeatedly, including non-integer
// input positions at the page edge. Check every output sample against the clock.
static void continuous(unsigned rate)
{
    begin(rate, false);
    unsigned target = rate * TARGET_MS / 1000;
    feed(0, target);
    unsigned consumed = 0;
    for (unsigned packet = 0; packet < 5000; ++packet) {
        assert(source_buffer_ms() == TARGET_MS);
        check_packet(rate, packet, 0);
        unsigned next = (uint64_t)(packet+1)*FRAMES*rate/RATE;
        feed(target + consumed, next-consumed);
        consumed = next;
    }
    assert(consumed > CAP && drops == 0 && underflows == 0);
}

// The sender emits silence without reading PCM. Preserve exactly the same
// first sample as before preroll, including on either side of the trim limit.
static void pair_opening(unsigned rate, unsigned packets, unsigned before)
{
    begin(rate, false);
    unsigned target = rate * TARGET_MS / 1000;
    unsigned extra = (uint64_t)(packets > 252 ? 252 : packets)*FRAMES*rate/RATE;
    unsigned skip = before > 2*target ? before-target : 0;
    feed(0, before);
    feed(before, extra);
    source_pair_preroll(packets);
    unsigned consumed = 0;
    for (unsigned packet = 0; packet < 128; ++packet) {
        check_packet(rate, packet, skip);
        unsigned next = (uint64_t)(packet+1)*FRAMES*rate/RATE;
        feed(before+extra+consumed, next-consumed);
        consumed = next;
        assert(drops == (skip != 0) && !underflows);
        assert(source_target_ms() == TARGET_MS);
        assert(source_buffer_ms() == (before+extra-skip)*1000u/rate);
    }
}

static void pair_preroll(unsigned rate)
{
    unsigned target = rate * TARGET_MS / 1000;
    for (unsigned packets = 126; packets <= 252; packets += 126) {
        pair_opening(rate, packets, rate * 19 / 10);
        pair_opening(rate, packets, 2*target);
        pair_opening(rate, packets, 2*target+1);
        pair_opening(rate, packets, 3*target);
    }
    pair_opening(rate, UINT32_MAX, 3*target);

    // A late BT start still needs only the normal 1.2 s to begin. A real
    // underrun then discards the allowance and uses the adaptive target.
    begin(rate, false);
    source_pair_preroll(252);
    feed(0, target-1);
    assert(source_read(output) && output[0] == 0);
    feed(target-1, 1);
    check_packet(rate, 0, 0);
    for (unsigned i = 0; i < 155 && !underflows; ++i) assert(source_read(output));
    assert(underflows == 1 && source_target_ms() == 1600);
    feed(0, 4*rate);
    assert(source_read(output) && drops == 1);
    assert(source_buffer_ms() >= 1592 && source_buffer_ms() < 1600);

    // Both a retry and a new track must restore single-output trimming.
    for (int retry = 0; retry <= 1; ++retry) {
        begin(rate, false);
        source_pair_preroll(252);
        if (retry) source_reset();
        else { buffer_mark_start(); source_begin(); }
        feed(0, 3*target);
        check_packet(rate, 0, 2*target);
        assert(drops == 1 && !underflows);
    }
    printf("%u Hz: paired 126/252 packet preroll preserves opening and PCM clock\n", rate);
}

static void gap(unsigned rate)
{
    begin(rate, false);
    unsigned target = rate * TARGET_MS / 1000;
    for (unsigned i = 0; i < target; ++i) {
        incoming[i][0] = 18000;
        incoming[i][1] = -18000;
    }
    push(target-1);
    assert(source_read(output));
    for (unsigned i = 0; i < 2*FRAMES; ++i) assert(output[i] == 0);
    push(1);
    assert(source_buffer_ms() == 1200);
    // No new input for just over a second, followed by a burst.
    for (int k = 0; k < 126; ++k) {
        assert(source_read(output));
        assert(output[0] == 18000 && output[1] == -18000);
    }
    assert(!drops && !underflows);
    push((uint64_t)126*FRAMES*rate/RATE);
    assert(source_read(output) && output[0] == 18000);
    assert(!drops && !underflows);
    unsigned packets = 1;
    while (!underflows && packets < 180) {
        assert(source_read(output));
        if (!underflows) ++packets;
    }
    assert(packets == 150 && underflows == 1);
    assert(output[0] == 18000 && output[1] == -18000);
    assert(output[2*FRAMES-2] == 0 && output[2*FRAMES-1] == 0);
    for (int i = 0; i < 20; ++i) {
        assert(source_read(output));
        for (int j = 0; j < 2*FRAMES; ++j) assert(output[j] == 0);
    }
    assert(underflows == 1);
    push(target);
    assert(source_read(output) && output[0] == 0 && output[1] == 0);
    assert(output[2*FRAMES-2] == 18000 && output[2*FRAMES-1] == -18000);
    assert(!drops);
    printf("%u Hz: recovered after 1006 ms gap, drained %u packets (%.1f ms) before fade\n",
           rate, packets, packets*FRAMES*1000./RATE);
}

// Replay the observed three one-second frame counts as evenly spaced SBC
// blocks. The missing PCM amounts to 1212 ms at 44.1 kHz, 1357 ms at 48 kHz.
static void input_dip(void)
{
    const unsigned received[] = {22528, 16896, 39424};
    unsigned packet = 0;
    for (unsigned sec = 0; sec < 3; ++sec) {
        unsigned packets = (sec + 1) * RATE / FRAMES - packet;
        unsigned blocks = received[sec] / 128;
        for (unsigned j = 0; j < packets; ++j) {
            push(((j+1)*blocks/packets - j*blocks/packets) * 128);
            assert(source_read(output));
        }
        packet += packets;
    }
}

static void adaptive_refill(unsigned rate)
{
    begin(rate, false);
    assert(source_target_ms() == TARGET_MS);
    for (unsigned i = 0; i < 2*rate; ++i) {
        incoming[i][0] = 18000;
        incoming[i][1] = -18000;
    }
    push(rate * TARGET_MS / 1000);
    input_dip();
    assert(underflows == 1 && !drops && source_target_ms() == 1600);
    assert(output[2*FRAMES-2] == 0);
    // Return at normal speed. Count one underrun for the entire refill.
    unsigned packet = 0;
    while (!output[2*FRAMES-2]) {
        ++packet;
        assert(packet < 205);
        push(packet*FRAMES*rate/RATE - (packet-1)*FRAMES*rate/RATE);
        assert(source_read(output));
    }
    assert(output[0] == 0 && output[2*FRAMES-2] == 18000);
    unsigned depth = source_buffer_ms();
    assert(depth >= 1592 && depth <= 1600);
    // No gradual speed change to manufacture extra margin.
    for (unsigned j = 0; j < 3000; ++j) {
        unsigned n = (uint64_t)(j+1)*FRAMES*rate/RATE - (uint64_t)j*FRAMES*rate/RATE;
        push(n);
        assert(source_read(output) && output[0] == 18000 && output[1] == -18000);
        assert(source_buffer_ms() == depth);
    }
    input_dip();
    assert(underflows == 1 && !drops && output[0] == 18000);
    printf("%u Hz: repeated three-second input dip absorbed at %u ms target\n",
           rate, source_target_ms());

    // A worse outage can raise the watermark once more, never indefinitely.
    for (unsigned expected = 2; expected <= 3; ++expected) {
        for (unsigned j = 0; j < 260 && underflows < expected; ++j)
            assert(source_read(output));
        assert(underflows == expected && source_target_ms() == 2000);
        push(rate * 2);
        assert(source_read(output) && output[2*FRAMES-2] == 18000);
    }
    buffer_mark_start();
    source_begin();
    assert(!source_buffer_ms() && source_target_ms() == TARGET_MS);

    // Sparse input must not wait for the extra safety margin indefinitely.
    push(rate * TARGET_MS / 1000);
    for (unsigned j = 0; j < 410; ++j) assert(source_read(output));
    assert(underflows == 4 && source_target_ms() == 1600);
    push(rate * TARGET_MS / 1000);
    assert(source_read(output) && output[2*FRAMES-2] == 18000);
    assert(source_target_ms() < 1210 && !drops);
    source_reset();
    assert(source_target_ms() == TARGET_MS && !source_buffer_ms());
}

static void short_clip(unsigned rate, unsigned total, unsigned preroll)
{
    begin(rate, false);
    feed(100, 300);   // abandoned PCM from a previous stream
    buffer_mark_start();
    feed(0, 137);
    source_begin();
    feed(137, total - 137);
    if (preroll) source_pair_preroll(preroll);
    if (total < rate * TARGET_MS / 1000) {
        assert(source_read(output)); // still waiting for prebuffer
        for (int j=0; j<2*FRAMES; j++) assert(output[j] == 0);
    }
    playing = false;
    unsigned frame = 0;
    while (source_read(output)) {
        for (int i=0; i<FRAMES; i++, frame++) {
            uint64_t pos = (uint64_t)frame * rate;
            unsigned r = pos / RATE;
            int t = pos % RATE;
            int want = r >= total ? 0 : r+1 == total ? sample(r) :
                (sample(r)*(RATE-t) + sample(r+1)*t) / RATE;
            assert(output[2*i] == want && output[2*i+1] == -want);
        }
        assert(frame < 4*RATE);
    }
    unsigned required = ((uint64_t)total*RATE+rate-1)/rate;
    assert(frame >= required && frame < required+FRAMES);
    assert(!source_buffer_ms() && !underflows && !drops);
}

static void edge_cases(void)
{
    begin(RATE, false);
    source_take_peak();
    incoming[0][1] = INT16_MIN;
    push(1);
    incoming[0][1] = 10;
    push(1);
    assert(source_take_peak() == 32768);
    assert(source_take_peak() == 0);

    begin(RATE, true);
    unsigned target = RATE * TARGET_MS / 1000;
    buffer_write((uint8_t *)incoming, target*2);
    assert(source_read(output));
    for (int i = 0; i < FRAMES; ++i) assert(output[i*2] == output[i*2+1]);

    begin(RATE, false);
    feed(0, target * 3);
    assert(source_read(output) && drops == 1 && output[0] == sample(target * 2));
    int prev = output[2*FRAMES-2];
    feed(0, target * 2);
    assert(source_read(output) && drops == 2 && output[0] == prev);
    assert(output[2*FRAMES-2] == sample(target + FRAMES-1));
    begin(RATE, false);
    push(CAP);
    push(1);
    assert(drops == 1 && source_buffer_ms() == CAP * 1000 / RATE);
    playing = false;
    source_reset();
    assert(!source_read(output) && !source_buffer_ms());
}

// Feed actual ESP-IDF 5.x configuration octets into the PCM queue. Using
// len/2 for joint stereo previously doubled the clock and folded L/R together.
static void negotiated_sbc(void)
{
    const unsigned rates[] = {48000, 44100, 32000, 16000};
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned mode = 1; mode <= 8; mode <<= 1) {
            sbc_format f = sbc_from_cie((0x10u << i) | mode);
            assert(f.hz == rates[i] && f.mono == (mode == 8));
            begin(f.hz, f.mono);
            unsigned n = f.hz * TARGET_MS / 1000, before = source_frames();
            for (unsigned j = 0; j < n; ++j) {
                incoming[j][0] = 18000;
                incoming[j][1] = -9000;
            }
            buffer_write((const uint8_t *)incoming, n * (mode == 8 ? 2 : 4));
            assert(source_frames() - before == n && source_buffer_ms() == TARGET_MS);
            assert(source_read(output));
            assert(output[0] == 18000 && output[1] == (mode == 8 ? 18000 : -9000));
            assert(!drops && !underflows);
        }
    }
    assert(!sbc_from_cie(0x00).hz && !sbc_from_cie(0x31).hz && !sbc_from_cie(0x2f).hz);
    puts("SBC: all 16 negotiated formats preserve frame counts and channels");
}

int main(void)
{
    buffer_init(storage);
    assert(!source_read(output));
    assert(TARGET_MS == 1200 && sizeof(storage) == 2u*1024*1024);
    // A discovery miss after three transport failures used to mute the
    // phone until the next STARTED event.
    assert(stream_retry_seconds(-1, 0) == 1 && stream_retry_seconds(-3, 1) == 2);
    assert(stream_retry_seconds(-1, 2) == 4 && stream_retry_seconds(-6, 3) == 8);
    assert(stream_retry_seconds(-6, 4) == 15 && stream_retry_seconds(-6, 5) == 30);
    assert(stream_retry_seconds(-1, UINT32_MAX) == 30);
    assert(!stream_retry_seconds(0, 0) && !stream_retry_seconds(403, 0));
    assert(!stream_retry_seconds(-2, 0) && !stream_retry_seconds(-5, 0));
    negotiated_sbc();
    continuous(sbc_from_cie(0x21).hz);
    continuous(sbc_from_cie(0x11).hz);
    continuous(32000);
    continuous(16000);
    gap(44100);
    gap(48000);
    adaptive_refill(44100);
    adaptive_refill(48000);
    const unsigned rates[] = {16000, 32000, 44100, 48000};
    for (unsigned i = 0; i < 4; ++i) short_clip(rates[i], rates[i] / 4 + 23, 0);
    short_clip(48000, 3 * 48000, 0); // SUSPEND before a slow RTSP setup finished
    pair_preroll(44100);
    pair_preroll(48000);
    short_clip(44100, 44100 / 4 + 23, 126);
    short_clip(48000, 3 * 48000, 252);
    edge_cases();
}
