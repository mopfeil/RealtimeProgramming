/* ex26 round-trip client (C) for the Python echo server (inter-language IPC).
 *
 *   cc -O2 -o rtt_client rtt_client.c
 *   ./rtt_client udp   [host] [port] [n] [period_us]
 *   ./rtt_client tcp   ...   TCP, TCP_NODELAY, one write per message
 *   ./rtt_client nagle ...   TCP with Nagle, header and payload in two writes
 *   ./rtt_client unix  /tmp/ex26.sock [n] [period_us]
 *
 * Sends n messages of 16 bytes (sequence number, send time, payload),
 * waits for each answer and prints min / median / 99 % / max round-trip time.
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

struct msg { uint32_t seq; uint32_t pad; uint64_t t_ns; };   /* 16 bytes */

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + ts.tv_nsec;
}

static int cmp(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

static int read_full(int fd, void *buf, size_t n) {          /* TCP: collect n bytes */
    size_t got = 0;
    while (got < n) {
        ssize_t r = recv(fd, (char *)buf + got, n - got, 0);
        if (r <= 0) return -1;
        got += r;
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "udp";
    int is_unix = !strcmp(mode, "unix");
    const char *host = argc > 2 ? argv[2] : (is_unix ? "/tmp/ex26.sock" : "127.0.0.1");
    int ai = is_unix ? 3 : 4;                                /* index of n */
    const char *port = (!is_unix && argc > 3) ? argv[3] : "5005";
    int n = argc > ai ? atoi(argv[ai]) : 1000;
    long period = argc > ai + 1 ? atol(argv[ai + 1]) : 1000;
    int udp = !strcmp(mode, "udp"), nagle = !strcmp(mode, "nagle");
    int fd;

    if (is_unix) {
        struct sockaddr_un a = {.sun_family = AF_UNIX};
        strncpy(a.sun_path, host, sizeof a.sun_path - 1);
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (connect(fd, (struct sockaddr *)&a, sizeof a)) { perror("connect"); return 1; }
    } else {
        struct addrinfo hints = {.ai_family = AF_INET,
                                 .ai_socktype = udp ? SOCK_DGRAM : SOCK_STREAM}, *res;
        if (getaddrinfo(host, port, &hints, &res)) { fprintf(stderr, "unknown host\n"); return 1; }
        fd = socket(res->ai_family, res->ai_socktype, 0);
        uint64_t t0 = now_ns();
        if (connect(fd, res->ai_addr, res->ai_addrlen)) { perror("connect"); return 1; }
        if (!udp) printf("TCP handshake: %.1f us\n", (now_ns() - t0) / 1e3);
        freeaddrinfo(res);
        int one = !nagle;
        if (!udp) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
        struct timeval tv = {.tv_sec = 1};                   /* UDP: 1 s = lost */
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    }

    uint64_t *rtt = calloc(n, sizeof *rtt);
    int lost = 0, ok = 0;
    uint64_t next = now_ns();
    for (int i = 0; i < n; i++) {
        struct msg m = {.seq = i, .t_ns = now_ns()}, r;
        if (nagle) {                                         /* write, write, read */
            send(fd, &m, 8, 0);
            send(fd, (char *)&m + 8, 8, 0);
        } else {
            send(fd, &m, sizeof m, 0);
        }
        int got = udp ? (recv(fd, &r, sizeof r, 0) == sizeof r ? 0 : -1)
                      : read_full(fd, &r, sizeof r);
        if (got == 0 && r.seq == (uint32_t)i) rtt[ok++] = now_ns() - m.t_ns;
        else lost++;
        next += period * 1000;                               /* absolute period */
        struct timespec ts = {next / 1000000000u, next % 1000000000u};
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
    }
    qsort(rtt, ok, sizeof *rtt, cmp);
    if (ok)
        printf("%-6s n=%d lost=%d  RTT min %.1f  median %.1f  99%% %.1f  max %.1f us\n", mode, ok, lost,
               rtt[0] / 1e3, rtt[ok / 2] / 1e3, rtt[ok * 99 / 100] / 1e3, rtt[ok - 1] / 1e3);
    else
        printf("%-6s no answers (lost=%d)\n", mode, lost);
    return 0;
}
