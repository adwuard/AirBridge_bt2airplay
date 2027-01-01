#include "raop.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RAOP_TEST_ALAC
#define SEND_PAIR raop_send_pair_alac
#else
#define SEND_PAIR raop_send_pair
#endif

#ifdef RAOP_TEST_UDP
#include <errno.h>
#include "udp_test.h"

#if defined(RAOP_TEST_PAIR_SYNC)
#include <assert.h>
#include <time.h>

static unsigned sync_sent, audio_sent, blocked;
static bool sync_timeout;
static int64_t first_block_us;

static int64_t monotonic_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

// Block the second send in each of the first two sync rounds, or keep one
// speaker blocked at startup. Observe retries before kernel buffering.
ssize_t test_sendto(int fd, const void *data, size_t length, int flags,
                    const struct sockaddr *address, socklen_t size)
{
    static uint8_t missing[20];
    static int retry_fd = -1;
    static int64_t release;
    const uint8_t *wire = data;
    bool sync = length >= 2 && wire[1] == 0xd4;
    bool audio = length >= 2 && (wire[1] & 0x7f) == 0x60;
    if (sync) {
        assert(length == sizeof missing);
        if (retry_fd >= 0) {
            assert(fd == retry_fd && !memcmp(wire, missing, sizeof missing));
            if (sync_timeout) {
                ++blocked;
                errno = ENOMEM;
                return -1;
            }
            // The periodic retry must leave the current RTP pair free to go
            // out, and keep the same anchor within the 40 ms retry window.
            if (sync_sent == 3) assert(audio_sent >= 2*127 && audio_sent <= 2*132);
            retry_fd = -1;
        } else if (sync_sent == 1 || sync_sent == 3) {
            assert(audio_sent == (sync_sent == 1 ? 0u : 2u*126));
            memcpy(missing, wire, sizeof missing);
            retry_fd = fd;
            if (sync_timeout) first_block_us = monotonic_us();
            errno = ENOMEM;
            return -1;
        }
    }
    if (audio) {
        assert(sync_sent >= 2);  // Neither speaker starts with a missing first sync.
        // Only one leg of pair 72 stalls. Never resend its successful peer.
        if (audio_sent == 2*72+1) {
            int64_t now = monotonic_us();
            if (!release) release = now + 16000;
            if (now < release) {
                ++blocked;
                errno = ENOMEM;
                return -1;
            }
        }
    }
    ssize_t sent = sendto(fd, data, length, flags, address, size);
    if (sent >= 0 && sync) ++sync_sent;
    if (sent >= 0 && audio) ++audio_sent;
    return sent;
}
#elif defined(RAOP_TEST_PAIR_STALL)
#include <time.h>

static unsigned audio_sent, stalled, bursts;
static bool both_blocked;

// One shared Wi-Fi outage starts on pair 120 and straddles the 1 s sync.
// Leave timing/control packets alone and exercise the sender's real retry loop.
ssize_t test_sendto(int fd, const void *data, size_t length, int flags,
                    const struct sockaddr *address, socklen_t size)
{
    const uint8_t *wire = data;
    bool audio = length >= 2 && (wire[1] & 0x7f) == 0x60;
    if (audio && audio_sent >= 2*120 && audio_sent < 2*131) {
        static int first_fd;
        static int64_t until, previous;
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        int64_t now = (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
        if (!until) { until = now + 85000; first_fd = fd; }
        if (now < until) {
            if (fd != first_fd) both_blocked = true;
            ++stalled;
            errno = ENOMEM;
            return -1;
        }
        // Check the first send of each recovering pair at the sender.
        // Receiver scheduling may group reads even when sends are paced.
        if (!(audio_sent & 1u)) {
            if (previous && now - previous < 1000) ++bursts;
            previous = now;
        }
    }
    ssize_t sent = sendto(fd, data, length, flags, address, size);
    if (sent >= 0 && audio) ++audio_sent;
    return sent;
}
#else
static unsigned sync_attempts, audio_sent, audio_faults, resend_faults, burst, max_burst;

// Select faults by packet type and progress so a retry gets the real socket.
// Keep the initial sync intact and simulate contention on the next one.
ssize_t test_sendto(int fd, const void *data, size_t length, int flags,
                    const struct sockaddr *address, socklen_t size)
{
    const uint8_t *wire = data;
    int type = length >= 2 ? wire[1] : -1;
    bool audio = type == 0xe0 || type == 0x60;
    if (type == 0xd4 && ++sync_attempts == 2) {
        errno = ENOMEM;
        return -1;
    }
    if (audio && ((audio_sent == 4 && audio_faults == 0) ||
                  (audio_sent == 11 && audio_faults == 1))) {
        errno = audio_faults++ == 0 ? ENOBUFS : EAGAIN;
        return -1;
    }
    if (type == 0xd6 && resend_faults < 2) {
        ++resend_faults;
        errno = EAGAIN;
        return -1;
    }
    ssize_t sent = sendto(fd, data, length, flags, address, size);
    if (sent >= 0 && audio) {
        ++audio_sent;
        burst = 0;
    } else if (sent >= 0 && type == 0xd6) {
        if (++burst > max_burst) max_burst = burst;
    }
    return sent;
}
#endif
#endif

typedef struct { FILE *audio; int packets, stop; unsigned preroll; } test_source;
static bool stop(void *ctx)
{
    test_source *s = ctx;
    return s->stop && s->packets >= s->stop;
}

static bool read_samples(void *ctx, int16_t *pcm)
{
    test_source *s = ctx;
    if (s->preroll && !s->packets && transport.pairs != s->preroll) {
        fprintf(stderr, "PCM read after %u preroll pairs, expected %u\n",
                (unsigned)transport.pairs, s->preroll);
        return false;
    }
    memset(pcm, 0, 4*FRAMES);
    s->packets++;
    return fread(pcm, 1, 4*FRAMES, s->audio) > 0;
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) return 1;
    const char *expected = getenv("AB_TEST_EXPECT_PREROLL");
    test_source source = {fopen(argv[2], "rb"), 0, atoi(argv[3]),
                          expected ? (unsigned)atoi(expected) : 0};
    if (!source.audio) return 2;
    pcm_input input = {.read=read_samples, .cancel=stop, .ctx=&source,
                       .unity_gain=getenv("AB_TEST_LIVE") != NULL,
                       .pair_preroll=getenv("AB_TEST_PREROLL") != NULL};
#ifdef RAOP_TEST_PAIR_SYNC
    sync_timeout = getenv("AB_TEST_SYNC_TIMEOUT") != NULL;
#endif
    int result = argc == 5
        ? SEND_PAIR("127.0.0.1", atoi(argv[1]), "127.0.0.1", atoi(argv[4]), input)
        : raop_send("127.0.0.1", atoi(argv[1]), input);
    // A retry, retransmission or failed original cannot add a second sample.
    unsigned measured=0;
    for (unsigned i=0;i<6;i++) measured+=transport.delay[i];
    if (measured!=transport.sent) {
        fprintf(stderr,"delay histogram: sampled %u, sent %u\n",measured,(unsigned)transport.sent);
        fclose(source.audio);
        return 5;
    }
    if (argc == 5 && !result) {
        // Both channels share one PCM read per packet, plus one EOF check.
        long bytes = ftell(source.audio);
        if (bytes < 0 || source.packets != 1 + (bytes + 4*FRAMES-1) / (4*FRAMES)) {
            fclose(source.audio);
            return 4;
        }
    }
#ifdef RAOP_TEST_UDP
#if defined(RAOP_TEST_PAIR_SYNC)
    if (sync_timeout) {
        // The 96 ms startup window should allow retries but never stall
        // indefinitely. Measure from the fault, excluding RTSP setup.
        int64_t elapsed = monotonic_us() - first_block_us;
        if (result != -1 || source.packets || audio_sent || transport.sent || transport.pairs ||
            !blocked || transport.busy != blocked + 1 || sync_sent != 1 || transport.sync_rounds ||
            transport.sync_misses != 1 || transport.sync_retries != blocked ||
            elapsed < 80000 || elapsed > 500000) {
            fprintf(stderr, "sync timeout: elapsed=%lldus retries=%u misses=%u reads=%d sent=%u\n",
                    (long long)elapsed, (unsigned)transport.sync_retries,
                    (unsigned)transport.sync_misses, source.packets, audio_sent);
            fclose(source.audio);
            return 3;
        }
    } else if (!blocked || transport.busy != blocked + 2 || transport.lost ||
        transport.sent != audio_sent || audio_sent != 2u * (source.packets - 1) ||
        transport.pairs != audio_sent / 2 || transport.pair_max_us < 15000 ||
        !transport.pair_over_frame || transport.unmatched || transport.sync_misses ||
        !(transport.delay[3]+transport.delay[4]+transport.delay[5]) ||
        sync_sent != 6 || transport.sync_rounds != 3 || transport.sync_retries != 2) {
        fprintf(stderr, "sync: pairs=%u skew=%uus rounds=%u retries=%u blocked=%u busy=%u\n",
                (unsigned)transport.pairs, (unsigned)transport.pair_max_us,
                (unsigned)transport.sync_rounds, (unsigned)transport.sync_retries,
                blocked, (unsigned)transport.busy);
        fclose(source.audio);
        return 3;
    }
#elif defined(RAOP_TEST_PAIR_STALL)
    if (!both_blocked || bursts || stalled != transport.busy || transport.lost ||
        transport.sent != audio_sent || audio_sent != 2u * (source.packets - 1)) {
        fprintf(stderr, "pair stall: blocked=%u busy=%u lost=%u sent=%u bursts=%u\n",
                stalled, (unsigned)transport.busy, (unsigned)transport.lost, audio_sent, bursts);
        fclose(source.audio);
        return 3;
    }
#else
    // Verify the test reached every injection point and serviced normal audio
    // between retransmission batches, independent of host scheduling jitter.
    if (sync_attempts < 3 || audio_faults != 2 || resend_faults != 2 ||
        !max_burst || max_burst > 2 || transport.sent != audio_sent ||
        transport.busy != 5 || transport.lost != 0 ||
        transport.requested != 16 || transport.resent != 16) {
        fprintf(stderr, "sync attempts=%u, audio faults=%u, resend faults=%u, max burst=%u\n",
                sync_attempts, audio_faults, resend_faults, max_burst);
        fclose(source.audio);
        return 3;
    }
#endif
#endif
    printf("%d\n", result);
    fclose(source.audio);
    return 0;
}
