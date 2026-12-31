#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "direct.h"
#include "buffer.h"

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
        assert(source_read(output));
        for (int i = 0; i < FRAMES; ++i) {
            uint64_t pos = ((uint64_t)packet*FRAMES+i)*rate;
            unsigned index = pos / RATE;
            int fraction = pos % RATE;
            int expected = (sample(index)*(RATE-fraction) + sample(index+1)*fraction)/RATE;
            assert(output[2*i] == expected && output[2*i+1] == -expected);
        }
        unsigned next = (uint64_t)(packet+1)*FRAMES*rate/RATE;
        feed(target + consumed, next-consumed);
        consumed = next;
    }
    assert(consumed > CAP && drops == 0 && underflows == 0);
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

static void short_clip(unsigned rate)
{
    begin(rate, false);
    feed(100, 300);   // abandoned PCM from a previous stream
    buffer_mark_start();
    feed(0, 137);
    source_begin();
    unsigned total = rate / 4 + 23;
    feed(137, total - 137);
    assert(source_read(output)); // still waiting for prebuffer
    for (int j=0; j<2*FRAMES; j++) assert(output[j] == 0);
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
        assert(frame < RATE);
    }
    unsigned required = (total*RATE+rate-1)/rate;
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

int main(void)
{
    buffer_init(storage);
    assert(!source_read(output));
    assert(TARGET_MS == 1200 && sizeof(storage) == 2u*1024*1024);
    continuous(44100);
    continuous(48000);
    continuous(32000);
    continuous(16000);
    gap(44100);
    gap(48000);
    short_clip(16000);
    short_clip(32000);
    short_clip(44100);
    short_clip(48000);
    edge_cases();
}
