#pragma once
#include "raop.h"

// A dual-output session sends the same signal on both channels of each
// receiver. In ALAC's mid/side representation the side is therefore all zero.
// The mid channel uses first differences, with no predictor search or heap.
typedef struct {
    uint8_t *p, *end;
    uint32_t bits;
    unsigned used;
    bool overflow;
} alac_writer;

static inline void alac_bits(alac_writer *w, unsigned value, unsigned width)
{
    // At most 17 new bits and 7 left over from a previous write.
    w->bits = (w->bits << width) | value;
    w->used += width;
    while (w->used >= 8) {
        w->used -= 8;
        if (w->p == w->end) w->overflow = true;
        else *w->p++ = (uint8_t)(w->bits >> w->used);
    }
}

static inline unsigned alac_log(unsigned n)
{
    return 31u - (unsigned)__builtin_clz(n | 1u);
}

static void alac_rice(alac_writer *w, unsigned x, unsigned k, unsigned raw_bits)
{
    unsigned divisor = (1u << k) - 1;
    unsigned q = x / divisor;
    if (q >= 9) {
        alac_bits(w, 511, 9);
        alac_bits(w, x, raw_bits);
        return;
    }
    alac_bits(w, (1u << (q+1)) - 2, q+1);
    unsigned rem = x - q * divisor;
    if (rem) alac_bits(w, rem+1, k);
    else alac_bits(w, 0, k-1);
}

// Match the 352-frame cookie in ANNOUNCE. 17 bits cover any delta of two
// signed 16-bit samples. The packet has no state shared with its neighbours.
static unsigned alac_encode_pair(uint8_t *dst, const int16_t mono[FRAMES], bool predict)
{
    alac_writer w = {.p=dst, .end=dst+4*FRAMES};
    alac_bits(&w, 1, 3);             // channel pair element
    alac_bits(&w, 0, 16);            // instance and reserved bits
    alac_bits(&w, 0, 4);             // full frame, no shifted bytes, compressed
    alac_bits(&w, 0x0101, 16);       // mid/side shift and weight
    alac_bits(&w, predict ? 0xf980 : 0x0980, 16);  // first-order or direct, pb factor 4
    alac_bits(&w, 0x0980, 16);       // zero side signal, no predictor
    unsigned history = 10, bias = 0;
    int previous = 0;
    for (unsigned i = 0; i < FRAMES; ) {
        int sample = mono[i++];
        int diff = sample - previous;
        previous = predict ? sample : 0;
        unsigned folded = diff < 0 ? (unsigned)(-2*diff-1) : (unsigned)(2*diff);
        // After a zero run, some decoders clamp Rice history before
        // applying the bias and others after. Only +32768 can disagree.
        // Use direct residuals for that packet, preserving every sample.
        if (bias && folded == 65536u) return 0;
        unsigned code = folded - bias;
        unsigned k = alac_log((history >> 9) + 3);
        alac_rice(&w, code, k > 14 ? 14 : k, 17);
        history = code > 65535 ? 65535 : history + 40*folded - ((40*history) >> 9);
        bias = 0;
        if (history < 128 && i < FRAMES) {
            unsigned start = i;
            while (i < FRAMES && mono[i] == previous) i++;
            unsigned run_k = 7 - alac_log(history) + ((history + 16) >> 6);
            alac_rice(&w, i-start, run_k, 16);
            history = 0;
            bias = 1; // the first delta after the run is necessarily nonzero
        }
    }
    alac_rice(&w, 0, 1, 17);
    alac_rice(&w, FRAMES-1, 4, 16);  // remaining side samples are zero
    alac_bits(&w, 7, 3);             // end element
    if (w.used) alac_bits(&w, 0, 8-w.used);
    return w.overflow ? 0 : (unsigned)(w.p-dst);
}

static unsigned alac_duplicate(uint8_t *dst, const int16_t mono[FRAMES])
{
    unsigned length = alac_encode_pair(dst, mono, true);
    return length ? length : alac_encode_pair(dst, mono, false);
}
