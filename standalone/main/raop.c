// Classic RAOP over IPv4. See ../NOTICE for the interoperability reference.
#include "raop.h"
#include "pair_alac.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#ifdef RAOP_TEST_UDP
#include "udp_test.h"
#define RAOP_SENDTO test_sendto
#else
#define RAOP_SENDTO sendto
#endif
#ifdef ESP_PLATFORM
#include "esp_random.h"
#include "esp_heap_caps.h"
#define RANDOM32 esp_random
#else
#define RANDOM32 arc4random
#endif

#define HISTORY 256
#define RTP_BYTES (12 + 4 * FRAMES)
#define LATENCY 22050
#define PENDING 64
#define RETRY_US 64000
// Paired sends share the radio. Stay below the 150 ms session guard and
// spread the backlog over successive slots once the interface recovers.
#define PAIR_RETRY_US 116000
#define PAIR_CATCHUP_US 2000
#define SYNC_PACKETS ((RATE + FRAMES - 1) / FRAMES)
#define ANCHOR_RETRY_US 16000
#define ANCHOR_LIMIT_US 96000
#define RESEND_US 4000
#define PAIR_RESEND_PAUSE_US 40000
raop_stats transport;
#ifndef RAOP_KEEPALIVE_US
#define RAOP_KEEPALIVE_US 10000000
#endif
#ifndef RAOP_RTSP_TIMEOUT_US
#define RAOP_RTSP_TIMEOUT_US 5000000
#endif
typedef struct {
    uint16_t seq;
    uint16_t port;
    int64_t expires;
} resend;

typedef struct stream {
    struct stream *other;
    int rtsp, audio, control, timing;
    unsigned local_control, local_timing;
    struct sockaddr_in audio_to, control_to;
    bool synced, alac;
    unsigned side, replies;
    int64_t next_sync;
    unsigned consecutive_lost;
    uint32_t ssrc;
    struct sockaddr_in peer;
    char local[16], url[80], session[80], response[4096], request[1536];
    unsigned id, token, cseq;
    const char *method; // One RTSP request in flight, or NULL.
    size_t sent, length, received;
    int64_t deadline;
    uint8_t (*backlog)[4 + RTP_BYTES];
    resend pending[PENDING];
    unsigned head, tail;
    int64_t next_resend;
    bool queued[HISTORY];
    uint16_t packet_bytes[HISTORY];
    pcm_input input;
} stream;

static int64_t now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p+2, v); }
static uint16_t get16(const uint8_t *p) { return (p[0] << 8) | p[1]; }
static void ntp(uint8_t *p, int64_t us)
{
    put32(p, 2208988800u + us / 1000000);
    put32(p+4, ((uint64_t)(us % 1000000) << 32) / 1000000);
}

static int udp_socket(unsigned *port)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = {.sin_family=AF_INET};
    socklen_t n = sizeof(a);
    if (fd < 0) return -1;
    if (bind(fd, (struct sockaddr *)&a, n) || getsockname(fd, (struct sockaddr *)&a, &n)) {
        close(fd);
        return -1;
    }
    *port = ntohs(a.sin_port);
    return fd;
}

// 1 = accepted by the network stack, 0 = transient backpressure, -1 = fatal.
// A success here cannot prove delivery to the receiver.
static int transmit(int fd, const uint8_t *data, size_t len, const struct sockaddr_in *to)
{
    if (RAOP_SENDTO(fd, data, len, 0, (const struct sockaddr *)to, sizeof(*to)) == (ssize_t)len)
        return 1;
    int err = errno;
    transport.last_errno = err;
    bool busy = err == ENOMEM || err == ENOBUFS || err == EAGAIN ||
                err == EWOULDBLOCK || err == EINTR;
    if (busy) ++transport.busy;
#ifdef ESP_PLATFORM
    if (!busy || transport.busy == 1 || !(transport.busy % 256))
        printf("RAOP UDP type=%02x errno=%d sent=%u busy=%u\n",
               data[1], err, (unsigned)transport.sent, (unsigned)transport.busy);
#endif
    return busy ? 0 : -1;
}

// Do not let a burst of NACKs fill the Wi-Fi queue ahead of new audio.
static void resend_one(stream *s, int64_t now)
{
    resend *job = &s->pending[s->head % PENDING];
    uint8_t *pkt = s->backlog[job->seq % HISTORY];
    if (now < job->expires && get16(pkt+6) == job->seq) {
        struct sockaddr_in to = s->peer;
        to.sin_port = job->port;
        int rc = transmit(s->control, pkt, s->packet_bytes[job->seq % HISTORY]+4, &to);
        s->next_resend = now + RESEND_US;
        if (!rc) return;
        if (rc > 0) ++transport.resent;
    }
    s->queued[job->seq % HISTORY] = false;
    ++s->head;
}

static void udp_event(stream *s, int fd)
{
    uint8_t buf[64];
    struct sockaddr_in from;
    socklen_t size = sizeof(from);
    int n = recvfrom(fd, buf, sizeof(buf), MSG_DONTWAIT, (struct sockaddr *)&from, &size);
    if (n < 2 || from.sin_addr.s_addr != s->peer.sin_addr.s_addr) return;
    if (fd == s->timing && n == 32 && buf[1] == 0xd2) {
        uint8_t reply[32] = {0x80,0xd3,0,7};
        memcpy(reply+8, buf+24, 8);
        ntp(reply+16, now_us());
        ntp(reply+24, now_us());
        if (transmit(fd, reply, sizeof(reply), &from) > 0) {
            ++s->replies;
            if (s->other) {
                if (s->side) transport.timing_right = s->replies;
                else transport.timing_left = s->replies;
            }
        }
    } else if (fd == s->control && n >= 8 && buf[1] == 0xd5) {
        unsigned count = get16(buf+6);
        transport.requested += count;
        int64_t expires = now_us() + 200000;
        for (unsigned j = 0; j < count && j < PENDING && s->tail - s->head < PENDING; j++) {
            uint16_t seq = get16(buf+4) + j;
            uint8_t *pkt = s->backlog[seq % HISTORY];
            if (!s->queued[seq % HISTORY] && pkt[0] == 0x80 && get16(pkt+6) == seq) {
                s->pending[s->tail++ % PENDING] = (resend){seq, from.sin_port, expires};
                s->queued[seq % HISTORY] = true;
            }
        }
    }
}

static int rtsp_error(stream *s, const char *reason)
{
#ifdef ESP_PLATFORM
    printf("RAOP %s: %s\n", s->method, reason);
#else
    (void)s;
    (void)reason;
#endif
    return -1;
}

static int rtsp_progress(stream *s);
static int request_ports(stream *s);
static int accept_ports(stream *s);

// A zero deadline waits for a handshake. With an RTP deadline, service a
// pending OPTIONS exchange only in the time left before the next audio packet.
static int wait_until(stream *s, int64_t until)
{
    for (;;) {
        if (!until && !s->method) return 0;
        if (s->input.cancel(s->input.ctx)) return -2;
        int64_t now = now_us();
        if (until && until <= now) return 0;
        int64_t wake = until ? until : s->deadline;
        fd_set reads, writes;
        FD_ZERO(&reads);
        FD_ZERO(&writes);
        int highest = -1;
        stream *peers[2] = {s, s->other};
        bool resend_ready = false;
        for (unsigned i = 0; i < 2 && peers[i]; i++) {
            stream *p = peers[i];
            if (p->method) {
                if (now >= p->deadline) return rtsp_error(p, "timeout");
                if (p->deadline < wake) wake = p->deadline;
                if (p->sent < p->length) FD_SET(p->rtsp, &writes);
                else FD_SET(p->rtsp, &reads);
                if (p->rtsp > highest) highest = p->rtsp;
            }
            if (p->head != p->tail && wake - now > 1000) {
                if (now >= p->next_resend) {
                    resend_ready = true;
                } else if (p->next_resend < wake) wake = p->next_resend;
            }
            FD_SET(p->control, &reads);
            FD_SET(p->timing, &reads);
            if (p->control > highest) highest = p->control;
            if (p->timing > highest) highest = p->timing;
        }
        // A waiting time probe takes precedence over retransmissions.
        int64_t left = resend_ready ? 0 : wake - now;
        if (left > 50000) left = 50000;
        struct timeval tv = {.tv_usec=left};
        int r = select(highest+1, &reads, &writes, NULL, &tv);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) {
            transport.last_errno = errno;
            return s->method ? rtsp_error(s, "select failed") : -1;
        }
        if (!r && !resend_ready) continue;
        for (unsigned i = 0; i < 2 && peers[i]; i++) {
            stream *p = peers[i];
            if (r && FD_ISSET(p->timing, &reads)) udp_event(p, p->timing);
        }
        for (unsigned i = 0; i < 2 && peers[i]; i++) {
            stream *p = peers[i];
            if (r && FD_ISSET(p->control, &reads)) udp_event(p, p->control);
            if (r && p->method && (FD_ISSET(p->rtsp, &reads) || FD_ISSET(p->rtsp, &writes))) {
                int rc = rtsp_progress(p);
                if (rc) return rc;
            }
            if (resend_ready && p->head != p->tail) {
                int64_t t = now_us();
                if (t >= p->next_resend && wake - t > 1000) resend_one(p, t);
            }
        }
    }
}

static const char *header(const stream *s, const char *key)
{
    const char *p = s->response;
    size_t n = strlen(key);
    while ((p = strstr(p, "\r\n"))) {
        p += 2;
        if (*p == '\r') break;
        if (!strncasecmp(p, key, n) && p[n] == ':') {
            p += n+1;
            while (*p == ' ') ++p;
            return p;
        }
    }
    return NULL;
}

// Advance only one ready operation. Partial writes, headers and response
// bodies carry over to the next select(), including across RTP deadlines.
static int rtsp_progress(stream *s)
{
    bool writing = s->sent < s->length;
    int n = writing
        ? send(s->rtsp, s->request+s->sent, s->length-s->sent, MSG_DONTWAIT)
        : recv(s->rtsp, s->response+s->received, sizeof(s->response)-s->received-1, MSG_DONTWAIT);
    if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
    if (n <= 0) return rtsp_error(s, writing ? "send failed" : "read failed or peer closed");
    if (writing) {
        s->sent += n;
        return 0;
    }
    s->received += n;
    s->response[s->received] = 0;
    char *end = strstr(s->response, "\r\n\r\n");
    if (!end) return s->received == sizeof(s->response)-1 ? rtsp_error(s, "header too large") : 0;
    const char *cl = header(s, "Content-Length");
    unsigned long bodylen = cl ? strtoul(cl, NULL, 10) : 0;
    size_t headlen = end+4-s->response;
    if (bodylen > sizeof(s->response)-1-headlen) return rtsp_error(s, "response too large");
    if (s->received < headlen + bodylen) return 0;
    int status = 0;
    if (sscanf(s->response, "RTSP/1.0 %3d", &status) != 1 || status < 100)
        return rtsp_error(s, "invalid status");
    const char *cseq = header(s, "CSeq");
    if (!cseq || strtoul(cseq, NULL, 10) != s->cseq) return rtsp_error(s, "invalid CSeq");
#ifdef ESP_PLATFORM
    if (status != 200 || strcmp(s->method, "OPTIONS"))
        printf("RAOP %s: RTSP %d\n", s->method, status);
#endif
    const char *method = s->method;
    s->method = NULL;
    if (status != 200) return status;
    // Advance each receiver independently. Neither RECORD is queued until
    // both SETUP replies have supplied valid session IDs and UDP ports.
    if (!strcmp(method, "ANNOUNCE")) return request_ports(s);
    if (!strcmp(method, "SETUP")) return accept_ports(s);
    return 0;
}

static int exchange(stream *s, const char *method, const char *extra, const char *body)
{
    const bool bye = !strcmp(method, "TEARDOWN");
    const bool options = !strcmp(method, "OPTIONS");
    // A partially transmitted request cannot be followed by a new request.
    if (s->method && (!bye || (s->sent && s->sent < s->length))) return -1;
    if (s->method && !s->sent) --s->cseq;
    int len = snprintf(s->request, sizeof(s->request),
        "%s %s RTSP/1.0\r\nCSeq: %u\r\nUser-Agent: AirPlay/550.10\r\n"
        "DACP-ID: %08X%08X\r\nActive-Remote: %u\r\nClient-Instance: %08X%08X\r\n"
        "%s%sContent-Length: %u\r\n\r\n%s", method, options ? "*" : s->url,
        ++s->cseq, s->id, s->token, s->token, s->token, s->id, s->session,
        extra, (unsigned)strlen(body), body);
    if (len < 0 || len >= (int)sizeof(s->request)) return -1;
    s->method = method;
    s->length = len;
    s->sent = s->received = 0;
    if (bye) {
        // Best effort even on cancellation. No audio remains to be scheduled.
        while (s->sent < s->length) {
            int n = send(s->rtsp, s->request+s->sent, s->length-s->sent, 0);
            if (n <= 0) return rtsp_error(s, "send failed");
            s->sent += n;
        }
        return 0;
    }
    s->deadline = now_us() + RAOP_RTSP_TIMEOUT_US;
    return 0;  // The common select loop drives all outstanding exchanges.
}

static int wait_all(stream *peers, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        int rc = wait_until(peers+i, 0);
        if (rc) return rc;
    }
    return 0;
}

static uint16_t transport_port(const char *line, const char *key)
{
    const char *v = strstr(line, key);
    if (!v || v >= line + strcspn(line, "\r\n")) return 0;
    long p = strtol(v + strlen(key), NULL, 10);
    return p > 0 && p <= 65535 ? (uint16_t)p : 0;
}

static int connect_rtsp(stream *s)
{
    int fd = s->rtsp;
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) return -1;
    if (connect(fd, (struct sockaddr *)&s->peer, sizeof(s->peer))) {
        if (errno != EINPROGRESS) return -1;
        fd_set writes;
        FD_ZERO(&writes);
        FD_SET(fd, &writes);
        struct timeval tv = {.tv_sec=4};
        int error = 0;
        socklen_t n = sizeof(error);
        if (select(fd+1, NULL, &writes, NULL, &tv) != 1 ||
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &n) || error) return -1;
    }
    if (fcntl(fd, F_SETFL, 0) < 0) return -1;
    struct timeval timeout = {.tv_sec=2};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    struct sockaddr_in addr;
    socklen_t size = sizeof(addr);
    if (getsockname(fd, (struct sockaddr *)&addr, &size) ||
        !inet_ntop(AF_INET, &addr.sin_addr, s->local, sizeof(s->local))) return -1;
    return 0;
}

static int setup_receiver(stream *s, const char *ip)
{
    char sdp[320];
    s->id = RANDOM32();
    s->token = RANDOM32();
    snprintf(s->url, sizeof(s->url), "rtsp://%s/%u", s->local, s->id);
    snprintf(sdp, sizeof(sdp),
        "v=0\r\no=iTunes %u 0 IN IP4 %s\r\ns=iTunes\r\nc=IN IP4 %s\r\nt=0 0\r\n"
        "m=audio 0 RTP/AVP 96\r\na=rtpmap:96 %s\r\n", s->id, s->local, ip,
        s->alac ? "AppleLossless\r\na=fmtp:96 352 0 16 40 10 14 2 255 0 0 44100"
                : "L16/44100/2");
    return exchange(s, "ANNOUNCE", "Content-Type: application/sdp\r\n", sdp);
}

static int request_ports(stream *s)
{
    char headers[200];
    snprintf(headers, sizeof(headers),
        "Transport: RTP/AVP/UDP;unicast;interleaved=0-1;mode=record;control_port=%u;timing_port=%u\r\n",
        s->local_control, s->local_timing);
    return exchange(s, "SETUP", headers, "");
}

static int accept_ports(stream *s)
{
    const char *tr = header(s, "Transport"), *session = header(s, "Session");
    if (!tr || !session) return -1;
    size_t session_len = strcspn(session, "; \t\r\n");
    if (!session_len || session_len > 60) return -1;
    snprintf(s->session, sizeof(s->session), "Session: %.*s\r\n", (int)session_len, session);
    s->audio_to = s->control_to = s->peer;
    s->audio_to.sin_port = htons(transport_port(tr, "server_port="));
    s->control_to.sin_port = htons(transport_port(tr, "control_port="));
    return s->audio_to.sin_port && s->control_to.sin_port ? 0 : -1;
}

static int record(stream *s, uint16_t seq, uint32_t stamp)
{
    char headers[128];
    s->ssrc = RANDOM32();
    snprintf(headers, sizeof(headers), "Range: npt=0-\r\nRTP-Info: seq=%u;rtptime=%u\r\n",
             seq, (unsigned)stamp);
    return exchange(s, "RECORD", headers, "");
}

static int synchronize(stream *s, int64_t due, uint32_t stamp)
{
    if (due < s->next_sync) return 0;
    uint8_t pkt[20] = {s->synced ? 0x80 : 0x90, 0xd4, 0, 7};
    put32(pkt+4, stamp - LATENCY);
    ntp(pkt+8, due);
    put32(pkt+16, stamp);
    int sent = transmit(s->control, pkt, sizeof(pkt), &s->control_to);
    if (sent < 0) return -1;
    if (sent) s->synced = true;
    s->next_sync = due + (sent ? 1000000 : 40000);
    return 0;
}

// Both receivers share one immutable RTP/NTP anchor per round. A busy
// socket retries its own copy without moving the next anchor or its peer.
typedef struct {
    uint8_t wire[20];
    unsigned pending, failures;
    int64_t retry, expires;
} stereo_clock;

static int pair_sync(stream *peers, stereo_clock *clock, uint64_t index,
                     int64_t due, uint32_t stamp, bool gate)
{
    bool fresh = index % SYNC_PACKETS == 0;
    if (fresh) {
        memcpy(clock->wire, index ? "\x80\xd4\x00\x07" : "\x90\xd4\x00\x07", 4);
        put32(clock->wire+4, stamp - LATENCY);
        ntp(clock->wire+8, due);
        put32(clock->wire+16, stamp);
        clock->pending = 3;
        clock->expires = now_us() + ANCHOR_LIMIT_US;
    } else if (!clock->pending || due < clock->retry) return 0;
    for (;;) {
        if (!fresh && now_us() >= clock->expires) {
            ++transport.sync_misses;
            clock->pending = 0;
            // Never start on just one local sync. During playback an isolated
            // miss keeps the previous mapping. Persistent loss reopens both.
            return gate || ++clock->failures >= 3 ? -1 : 0;
        }
        for (unsigned i = 0; i < 2; i++) {
            if (!(clock->pending & (1u << i))) continue;
            if (!fresh) ++transport.sync_retries;
            int rc = transmit(peers[i].control, clock->wire, sizeof(clock->wire),
                              &peers[i].control_to);
            if (rc < 0) return -1;
            if (rc) clock->pending &= ~(1u << i);
        }
        if (!clock->pending) {
            ++transport.sync_rounds;
            clock->failures = 0;
            return 0;
        }
        if (!gate) {
            clock->retry = due + ANCHOR_RETRY_US;
            return 0;
        }
        int rc = wait_until(peers, now_us()+2000);
        if (rc) return rc;
        fresh = false;
    }
}

#ifdef ESP_PLATFORM
// Diagnostic only. A RECORD header is not a measurement of playout skew.
static int reported_latency(const stream *s)
{
    const char *value = header(s, "Audio-Latency");
    if (!value || *value < '0' || *value > '9') return -1;
    char *end;
    unsigned long frames = strtoul(value, &end, 10);
    return frames <= 10*RATE && (*end == '\r' || *end == '\n') ? (int)frames : -1;
}
#endif

static uint8_t *packet_header(stream *s, uint16_t seq, uint32_t stamp, bool first)
{
    uint8_t *cached = s->backlog[seq % HISTORY];
    memcpy(cached, "\x80\xd6\x00\x01", 4);
    uint8_t *rtp = cached + 4;
    rtp[0] = 0x80;
    rtp[1] = first ? 0xe0 : 0x60;
    put16(rtp+2, seq);
    put32(rtp+4, stamp);
    put32(rtp+8, s->ssrc);
    return rtp;
}

// Apply the quiet preview envelope only to onboard clips. Both speakers get their assigned
// mono signal on both channels, even when the individual receiver downmixes.
static bool packet_audio(stream *peers, const int16_t *pcm, uint8_t *rtp[2], unsigned *ramp)
{
    _Static_assert(FRAMES == 352 && RATE == 44100, "Match the announced ALAC format");
    int16_t mono[2][FRAMES];
    const bool preview = !peers->input.unity_gain;
    bool advance = preview && *ramp != 0;
    if (preview && !advance) {
        for (unsigned i = 0; i < 2*FRAMES; ++i) {
            if (pcm[i]) { advance = true; break; }
        }
    }
    for (int i = 0; i < FRAMES; i++) {
        for (int c = 0; c < 2; c++) {
            // Do not raise the phone's media volume or set a receiver volume.
            // Forward live PCM at unity, including the full int16_t range.
            int32_t sample = pcm[2*i+c];
            if (preview) {
                sample /= 4;
                if (*ramp < 2*RATE) sample = sample * (int32_t)*ramp / (2*RATE);
            }
            if (peers->alac) {
                mono[c][i] = (int16_t)sample;
            } else if (rtp[1]) {
                put16(rtp[c]+12+i*4, (uint16_t)sample);
                put16(rtp[c]+14+i*4, (uint16_t)sample);
            } else {
                put16(rtp[0]+12+i*4+c*2, (uint16_t)sample);
            }
        }
        if (advance && *ramp < 2*RATE) ++*ramp;
    }
    unsigned slot = get16(rtp[0]+2) % HISTORY;
    for (unsigned i = 0; i < (rtp[1] ? 2 : 1); ++i) {
        unsigned len = peers->alac ? alac_duplicate(rtp[i]+12, mono[i]) : 4*FRAMES;
        if (!len) return false;
        peers[i].packet_bytes[slot] = 12 + len;
    }
    return true;
}

// Give each receiver one send attempt before waiting on a busy interface.
// A successful packet must never be repeated just because its peer is late.
static int send_audio(stream *peers, unsigned count, uint8_t *rtp[2], int64_t due)
{
    unsigned pending = (1u << count) - 1;
    int64_t accepted = -1;
    unsigned successes = 0;
    const int64_t deadline = due + (count == 2 ? PAIR_RETRY_US : RETRY_US);
    // Alternate first access to the shared Wi-Fi queue by RTP sequence parity.
    unsigned seq = get16(rtp[0]+2);
    unsigned first = count == 2 ? (seq & 1u) : 0;
    for (;;) {
        for (unsigned turn = 0; turn < count; ++turn) {
            unsigned i = first ^ turn;
            if (!(pending & (1u << i))) continue;
            stream *s = &peers[i];
            unsigned len = s->packet_bytes[seq % HISTORY];
            int sent = transmit(s->audio, rtp[i], len, &s->audio_to);
            int64_t now = now_us();
            unsigned late = now > due ? (unsigned)((now - due)/1000) : 0;
            if (late > transport.late_ms) transport.late_ms = late;
            if (sent > 0) {
                if (count == 2 && ++successes == 2) {
                    unsigned delta = (unsigned)(now - accepted);
                    if (delta > transport.pair_max_us) transport.pair_max_us = delta;
                    if (delta > FRAMES * 1000000u / RATE) ++transport.pair_over_frame;
                    ++transport.pairs;
                }
                accepted = now;
                // Count one accepted original, never a retry attempt or retransmit.
                ++transport.delay[raop_delay_bucket(late)];
                ++transport.sent;
                transport.audio_bytes += len - 12;
                s->consecutive_lost = 0;
            } else {
                // Both speakers share one radio. Reserve it for fresh audio on congestion.
                if (!sent && count == 2)
                    peers[0].next_resend = peers[1].next_resend = now + PAIR_RESEND_PAUSE_US;
                else
                    s->next_resend = now + 10000;
                if (!sent && now < deadline) continue;
                ++transport.lost;
                if (sent < 0 || ++s->consecutive_lost >= 125) {
                    if (successes == 1) ++transport.unmatched;
                    return -1;
                }
            }
            pending &= ~(1u << i);
        }
        if (!pending) {
            if (count == 2 && successes == 1) ++transport.unmatched;
            return 0;
        }
        int rc = wait_until(peers, now_us() + 2000);
        if (rc) {
            if (successes == 1) ++transport.unmatched;
            return rc;
        }
    }
}

static int play(stream *peers, unsigned count)
{
    uint16_t seq = RANDOM32();
    uint32_t stamp = RANDOM32();
    for (unsigned i = 0; i < count; ++i) {
        int rc = record(&peers[i], seq, stamp);
        if (rc) return rc;
    }
    int ready = wait_all(peers, count);
    if (ready) return ready;
#ifdef ESP_PLATFORM
    if (count == 2) printf("Stereo declared_frames=%d/%d\n",
                           reported_latency(peers), reported_latency(peers+1));
#endif
    stereo_clock clock = {0};
    unsigned warm = count == 2 && peers->input.pair_preroll ? SYNC_PACKETS : 0;
    int64_t start = now_us(), keepalive = start, earliest = 0;
    unsigned recovery = 0;
    int16_t pcm[2 * FRAMES];
    unsigned ramp = 0;
    pcm_input input = peers->input;
    for (uint64_t index = 0; ; index++) {
        int64_t due = start + index * FRAMES * 1000000ULL / RATE;
        int rc = wait_until(peers, due);
        if (rc) return rc;
        if (input.cancel(input.ctx)) return -2;
        // Warm up on the real session clock, with no reads from either
        // channel. Some receivers send no timing probes, so bound the wait.
        if (warm && index == SYNC_PACKETS &&
            (!peers[0].replies || !peers[1].replies || transport.lost))
            warm = 2 * SYNC_PACKETS;
        if (count == 2) {
            if ((rc = pair_sync(peers, &clock, index, due, stamp, index <= warm))) return rc;
        }
        if (index < warm) {
            memset(pcm, 0, sizeof(pcm));
            transport.preroll = (unsigned)index + 1;
        } else if (!input.read(input.ctx, pcm)) break;
        if (now_us() - due > 150000) return -3;
        if (count == 1 && (rc = synchronize(peers, due, stamp))) return rc;
        uint8_t *rtp[2] = {NULL, NULL};
        for (unsigned i = 0; i < count; ++i)
            rtp[i] = packet_header(&peers[i], seq, stamp, index == 0);
        if (!packet_audio(peers, pcm, rtp, &ramp)) return -4;
        // Only pace a short burst after actual backpressure. Time spent
        // encoding and sending already contributes to this spacing. An
        // unconditional extra select per pair can starve the ESP32 sender.
        if (recovery && earliest > due && now_us() < earliest) {
            if ((rc = wait_until(peers, earliest))) return rc;
        }
        unsigned busy = transport.busy;
        if ((rc = send_audio(peers, count, rtp, due))) return rc;
        // Both receivers need the stream-start marker. Never progress to
        // audible samples if either initial original failed locally.
        if (!index && count == 2 && transport.lost) return -1;
        if (count == 2 && transport.busy != busy) recovery = 12;
        else if (recovery) --recovery;
        if (recovery) earliest = now_us() + PAIR_CATCHUP_US;
        seq++;
        stamp += FRAMES;
        if (due - keepalive >= RAOP_KEEPALIVE_US) {
            for (unsigned i = 0; i < count; ++i)
                if ((rc = exchange(&peers[i], "OPTIONS", "", ""))) return rc;
            keepalive = due;
        }
    }
    return wait_until(peers, now_us() + 1000000);
}

static int open_receiver(stream *s, const char *ipv4, uint16_t port, pcm_input input)
{
    s->input = input;
    s->peer.sin_family = AF_INET;
    s->peer.sin_port = htons(port);
    s->audio = socket(AF_INET, SOCK_DGRAM, 0);
    s->rtsp = socket(AF_INET, SOCK_STREAM, 0);
    s->control = udp_socket(&s->local_control);
    s->timing = udp_socket(&s->local_timing);
#ifdef ESP_PLATFORM
    // Use the WMM video queue for the high-rate stream. It retains A-MPDU
    // aggregation. Keep sparse timing/control traffic off that busy queue.
    int vi = 4 << 5;
    if (s->audio >= 0 && setsockopt(s->audio, IPPROTO_IP, IP_TOS, &vi, sizeof(vi)))
        printf("RAOP audio QoS unavailable: errno=%d\n", errno);
#endif
    if (s->rtsp >= 0 && s->audio >= 0 && s->control >= 0 && s->timing >= 0 &&
        inet_pton(AF_INET, ipv4, &s->peer.sin_addr) == 1 && !connect_rtsp(s)) {
#ifdef ESP_PLATFORM
        s->backlog = heap_caps_calloc(HISTORY, sizeof(*s->backlog), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        s->backlog = calloc(HISTORY, sizeof(*s->backlog));
#endif
        return s->backlog ? 0 : -4;
    }
    return -1;
}

static void close_receiver(stream *s)
{
    int fds[] = {s->control,s->timing,s->audio,s->rtsp};
    for (unsigned i = 0; i < 4; ++i) if (fds[i] >= 0) close(fds[i]);
    free(s->backlog);
}

static int run(const char *left, uint16_t left_port, const char *right,
               uint16_t right_port, pcm_input input, bool alac)
{
    ++transport.generation;
    transport.codec = alac ? 2 : 1;
    transport.audio_bytes = 0;
    for (unsigned i=0;i<6;i++) transport.delay[i]=0;
    transport.sent = transport.busy = transport.lost = 0;
    transport.requested = transport.resent = transport.late_ms = 0;
    transport.pairs = transport.pair_max_us = transport.pair_over_frame = transport.unmatched = 0;
    transport.sync_rounds = transport.sync_retries = transport.sync_misses = transport.preroll = 0;
    transport.timing_left = transport.timing_right = 0;
    transport.last_errno = 0;
    ++transport.generation;
    const char *ips[] = {left, right};
    uint16_t ports[] = {left_port, right_port};
    unsigned count = right ? 2 : 1;
    stream *peers = calloc(count, sizeof(*peers));
    if (!peers) return -4;
    int rc = 0;
    unsigned opened = 0;
    for (unsigned i = 0; i < count; ++i) {
        opened++;
        peers[i].side = i;
        peers[i].alac = alac;
        if ((rc = open_receiver(&peers[i], ips[i], ports[i], input))) goto done;
    }
    if (right) {
        peers[0].other = &peers[1];
        peers[1].other = &peers[0];
    }
    for (unsigned i = 0; i < count; ++i)
        if ((rc = setup_receiver(&peers[i], ips[i]))) goto done;
    if (!(rc = wait_all(peers, count))) rc = play(peers, count);
done:
    for (unsigned i = 0; i < opened; ++i)
        if (*peers[i].session) exchange(&peers[i], "TEARDOWN", "", "");
    for (unsigned i = 0; i < opened; ++i) close_receiver(&peers[i]);
    free(peers);
    return rc;
}

int raop_send(const char *ipv4, uint16_t port, pcm_input input)
{
    return run(ipv4, port, NULL, 0, input, false);
}

static int send_pair(const char *left, uint16_t left_port, const char *right,
                     uint16_t right_port, pcm_input input, bool alac)
{
    if (!left || !right || !left_port || !right_port ||
        (left_port == right_port && !strcmp(left, right))) return -6;
    return run(left, left_port, right, right_port, input, alac);
}

int raop_send_pair(const char *left, uint16_t left_port,
                   const char *right, uint16_t right_port, pcm_input input)
{
    return send_pair(left, left_port, right, right_port, input, false);
}

int raop_send_pair_alac(const char *left, uint16_t left_port,
                        const char *right, uint16_t right_port, pcm_input input)
{
    return send_pair(left, left_port, right, right_port, input, true);
}
