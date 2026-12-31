#include "raop.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RAOP_TEST_UDP
#include <errno.h>
#include "udp_test.h"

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

typedef struct { FILE *audio; int packets, stop; } test_source;
static bool stop(void *ctx)
{
    test_source *s = ctx;
    return s->stop && s->packets >= s->stop;
}

static bool read_samples(void *ctx, int16_t *pcm)
{
    test_source *s = ctx;
    memset(pcm, 0, 4*FRAMES);
    s->packets++;
    return fread(pcm, 1, 4*FRAMES, s->audio) > 0;
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) return 1;
    test_source source = {fopen(argv[2], "rb"), 0, atoi(argv[3])};
    if (!source.audio) return 2;
    pcm_input input = {read_samples, stop, &source};
    int result = argc == 5
        ? raop_send_pair("127.0.0.1", atoi(argv[1]), "127.0.0.1", atoi(argv[4]), input)
        : raop_send("127.0.0.1", atoi(argv[1]), input);
    if (argc == 5 && !result) {
        // Both channels share one PCM read per packet, plus one EOF check.
        long bytes = ftell(source.audio);
        if (bytes < 0 || source.packets != 1 + (bytes + 4*FRAMES-1) / (4*FRAMES)) {
            fclose(source.audio);
            return 4;
        }
    }
#ifdef RAOP_TEST_UDP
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
    printf("%d\n", result);
    fclose(source.audio);
    return 0;
}
