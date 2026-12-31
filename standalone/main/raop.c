// Classic RAOP over IPv4. See ../NOTICE for the interoperability reference.
#include "raop.h"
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
#define RESEND_US 4000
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
    bool synced;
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
        int rc = transmit(s->control, pkt, RTP_BYTES+4, &to);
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
        transmit(fd, reply, sizeof(reply), &from);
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
        bool serviced = false;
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
                    resend_one(p, now);
                    serviced = true;
                } else if (p->next_resend < wake) wake = p->next_resend;
            }
            FD_SET(p->control, &reads);
            FD_SET(p->timing, &reads);
            if (p->control > highest) highest = p->control;
            if (p->timing > highest) highest = p->timing;
        }
        if (serviced) continue;
        int64_t left = wake - now;
        if (left > 50000) left = 50000;
        struct timeval tv = {.tv_usec=left};
        int r = select(highest+1, &reads, &writes, NULL, &tv);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) {
            transport.last_errno = errno;
            return s->method ? rtsp_error(s, "select failed") : -1;
        }
        if (r == 0) continue;
        // Keep servicing the first receiver while the second negotiates.
        for (unsigned i = 0; i < 2 && peers[i]; i++) {
            stream *p = peers[i];
            if (FD_ISSET(p->timing, &reads)) udp_event(p, p->timing);
            if (FD_ISSET(p->control, &reads)) udp_event(p, p->control);
            if (p->method && (FD_ISSET(p->rtsp, &reads) || FD_ISSET(p->rtsp, &writes))) {
                int rc = rtsp_progress(p);
                if (rc) return rc;
            }
        }
    }
}

static const char *header(stream *s, const char *key)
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
    s->method = NULL;
    return status == 200 ? 0 : status;
}

static int exchange(stream *s, const char *method, const char *extra, const char *body)
{
    const bool bye = !strcmp(method, "TEARDOWN");
    const bool async = !strcmp(method, "OPTIONS");
    // A partially transmitted request cannot be followed by a new request.
    if (s->method && (!bye || (s->sent && s->sent < s->length))) return -1;
    if (s->method && !s->sent) --s->cseq;
    int len = snprintf(s->request, sizeof(s->request),
        "%s %s RTSP/1.0\r\nCSeq: %u\r\nUser-Agent: AirPlay/550.10\r\n"
        "DACP-ID: %08X%08X\r\nActive-Remote: %u\r\nClient-Instance: %08X%08X\r\n"
        "%s%sContent-Length: %u\r\n\r\n%s", method, async ? "*" : s->url,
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
    return async ? 0 : wait_until(s, 0);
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
    char sdp[320], headers[200];
    s->id = RANDOM32();
    s->token = RANDOM32();
    snprintf(s->url, sizeof(s->url), "rtsp://%s/%u", s->local, s->id);
    snprintf(sdp, sizeof(sdp),
        "v=0\r\no=iTunes %u 0 IN IP4 %s\r\ns=iTunes\r\nc=IN IP4 %s\r\nt=0 0\r\n"
        "m=audio 0 RTP/AVP 96\r\na=rtpmap:96 L16/44100/2\r\n", s->id, s->local, ip);
    int rc = exchange(s, "ANNOUNCE", "Content-Type: application/sdp\r\n", sdp);
    if (rc) return rc;
    snprintf(headers, sizeof(headers),
        "Transport: RTP/AVP/UDP;unicast;interleaved=0-1;mode=record;control_port=%u;timing_port=%u\r\n",
        s->local_control, s->local_timing);
    if ((rc = exchange(s, "SETUP", headers, ""))) return rc;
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

// Compute the gain once per sample. Paired speakers each receive their assigned
// mono signal on both channels, even when the individual receiver downmixes.
static void packet_audio(const int16_t *pcm, uint8_t *rtp[2], unsigned *ramp)
{
    bool advance = *ramp != 0;
    if (!advance) {
        for (unsigned i = 0; i < 2*FRAMES; ++i) {
            if (pcm[i]) { advance = true; break; }
        }
    }
    for (int i = 0; i < FRAMES; i++) {
        for (int c = 0; c < 2; c++) {
            int32_t sample = pcm[2*i+c] / 4;
            if (*ramp < 2*RATE) sample = sample * (int32_t)*ramp / (2*RATE);
            if (rtp[1]) {
                put16(rtp[c]+12+i*4, (uint16_t)sample);
                put16(rtp[c]+14+i*4, (uint16_t)sample);
            } else {
                put16(rtp[0]+12+i*4+c*2, (uint16_t)sample);
            }
        }
        if (advance && *ramp < 2*RATE) ++*ramp;
    }
}

// Give each receiver one send attempt before waiting on a busy interface.
// A successful packet must never be repeated just because its peer is late.
static int send_audio(stream *peers, unsigned count, uint8_t *rtp[2], int64_t due)
{
    unsigned pending = (1u << count) - 1;
    for (;;) {
        for (unsigned i = 0; i < count; ++i) {
            if (!(pending & (1u << i))) continue;
            stream *s = &peers[i];
            int sent = transmit(s->audio, rtp[i], RTP_BYTES, &s->audio_to);
            int64_t now = now_us();
            unsigned late = now > due ? (unsigned)((now - due)/1000) : 0;
            if (late > transport.late_ms) transport.late_ms = late;
            if (sent > 0) {
                ++transport.sent;
                s->consecutive_lost = 0;
            } else {
                s->next_resend = now + 10000;
                if (!sent && now < due + RETRY_US) continue;
                ++transport.lost;
                if (sent < 0 || ++s->consecutive_lost >= 125) return -1;
            }
            pending &= ~(1u << i);
        }
        if (!pending) return 0;
        int rc = wait_until(peers, now_us() + 2000);
        if (rc) return rc;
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
    int64_t start = now_us(), keepalive = start;
    int16_t pcm[2 * FRAMES];
    unsigned ramp = 0;
    pcm_input input = peers->input;
    for (uint64_t index = 0; ; index++) {
        int64_t due = start + index * FRAMES * 1000000ULL / RATE;
        int rc = wait_until(peers, due);
        if (rc) return rc;
        if (input.cancel(input.ctx)) return -2;
        if (!input.read(input.ctx, pcm)) break;
        if (now_us() - due > 150000) return -3;
        uint8_t *rtp[2] = {NULL, NULL};
        for (unsigned i = 0; i < count; ++i) {
            if ((rc = synchronize(&peers[i], due, stamp))) return rc;
            rtp[i] = packet_header(&peers[i], seq, stamp, index == 0);
        }
        packet_audio(pcm, rtp, &ramp);
        if ((rc = send_audio(peers, count, rtp, due))) return rc;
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
               uint16_t right_port, pcm_input input)
{
    transport.sent = transport.busy = transport.lost = 0;
    transport.requested = transport.resent = transport.late_ms = 0;
    transport.last_errno = 0;
    const char *ips[] = {left, right};
    uint16_t ports[] = {left_port, right_port};
    unsigned count = right ? 2 : 1;
    stream *peers = calloc(count, sizeof(*peers));
    if (!peers) return -4;
    int rc = 0;
    unsigned opened = 0;
    for (unsigned i = 0; i < count; ++i) {
        opened++;
        if ((rc = open_receiver(&peers[i], ips[i], ports[i], input))) goto done;
    }
    if (right) {
        peers[0].other = &peers[1];
        peers[1].other = &peers[0];
    }
    for (unsigned i = 0; i < count; ++i)
        if ((rc = setup_receiver(&peers[i], ips[i]))) goto done;
    rc = play(peers, count);
done:
    for (unsigned i = 0; i < opened; ++i)
        if (*peers[i].session) exchange(&peers[i], "TEARDOWN", "", "");
    for (unsigned i = 0; i < opened; ++i) close_receiver(&peers[i]);
    free(peers);
    return rc;
}

int raop_send(const char *ipv4, uint16_t port, pcm_input input)
{
    return run(ipv4, port, NULL, 0, input);
}

int raop_send_pair(const char *left, uint16_t left_port,
                   const char *right, uint16_t right_port, pcm_input input)
{
    if (!left || !right || !left_port || !right_port ||
        (left_port == right_port && !strcmp(left, right))) return -6;
    return run(left, left_port, right, right_port, input);
}
