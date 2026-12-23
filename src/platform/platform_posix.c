/* platform_posix.c - memoria, file, tempo, thread, rete TCP: POSIX (Linux, e EX-OS tramite la sua libc). */
#define _POSIX_C_SOURCE 200809L
#include "platform.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <signal.h>

int plat_chdir_app_root(const char *argv0, const char *marker)
{
    if (access(marker, F_OK) == 0) return 0;
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) exe[n] = 0;
    else if (argv0 && strchr(argv0, '/') && strlen(argv0) < sizeof exe) strcpy(exe, argv0);
    else return -1;
    for (int up = 0; up < 3; up++) {               /* cartella del programma, poi quelle sopra */
        char *sl = strrchr(exe, '/');
        if (!sl) return -1;
        *sl = 0;
        const char *d = exe[0] ? exe : "/";
        char probe[1200];
        snprintf(probe, sizeof probe, "%s/%s", d, marker);
        if (access(probe, F_OK) == 0) return chdir(d);
    }
    return -1;
}


/* ---- memoria e file ---- */
void *plat_alloc(size_t n)  { return malloc(n); }
void *plat_calloc(size_t n) { return calloc(1, n); }
void  plat_free(void *p)    { free(p); }

uint8_t *plat_file_read(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t *buf = malloc((size_t)len + 1);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) { free(buf); fclose(f); return NULL; }
    fclose(f);
    buf[len] = 0;
    if (size) *size = (size_t)len;
    return buf;
}

int plat_mkdir(const char *path) { return mkdir(path, 0700) == 0 || errno == EEXIST ? 0 : -1; }

FILE *plat_file_create_private(const char *path)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return NULL;
    FILE *f = fdopen(fd, "wb");
    if (!f) close(fd);
    return f;
}

/* ---- tempo ---- */
uint64_t plat_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

int64_t plat_time_unix(void) { return (int64_t)time(NULL); }

void plat_sleep_ms(unsigned ms)
{
    struct timespec ts = { ms / 1000u, (long)(ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
}

int plat_random(void *buf, size_t n)
{
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f) return -1;
    size_t r = fread(buf, 1, n, f);
    fclose(f);
    return r == n ? 0 : -1;
}

/* ---- thread ---- */
struct plat_thread { pthread_t t; };
struct plat_mutex  { pthread_mutex_t m; };

plat_thread *plat_thread_create(void *(*fn)(void *), void *arg)
{
    plat_thread *t = malloc(sizeof *t);
    if (!t) return NULL;
    if (pthread_create(&t->t, NULL, fn, arg) != 0) { free(t); return NULL; }
    return t;
}

void *plat_thread_join(plat_thread *t)
{
    void *ret = NULL;
    if (!t) return NULL;
    pthread_join(t->t, &ret);
    free(t);
    return ret;
}

plat_mutex *plat_mutex_create(void)
{
    plat_mutex *m = malloc(sizeof *m);
    if (m) pthread_mutex_init(&m->m, NULL);
    return m;
}
void plat_mutex_destroy(plat_mutex *m) { if (m) { pthread_mutex_destroy(&m->m); free(m); } }
void plat_mutex_lock(plat_mutex *m)    { pthread_mutex_lock(&m->m); }
void plat_mutex_unlock(plat_mutex *m)  { pthread_mutex_unlock(&m->m); }

/* ---- rete TCP ---- */
struct plat_sock { int fd; };

static plat_sock *wrap(int fd)
{
    plat_sock *s = malloc(sizeof *s);
    if (!s) { close(fd); return NULL; }
    s->fd = fd;
    int fl = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    signal(SIGPIPE, SIG_IGN);
    return s;
}

plat_sock *plat_tcp_listen_on(const char *addr, int port, int *bound_port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return NULL;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (addr && addr[0] && inet_pton(AF_INET, addr, &a.sin_addr) != 1) { close(fd); return NULL; }
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 16) != 0) { close(fd); return NULL; }
    if (bound_port) {
        socklen_t l = sizeof a;
        getsockname(fd, (struct sockaddr *)&a, &l);
        *bound_port = ntohs(a.sin_port);
    }
    return wrap(fd);
}

plat_sock *plat_tcp_listen(int port, int *bound_port) { return plat_tcp_listen_on(NULL, port, bound_port); }

plat_sock *plat_tcp_accept(plat_sock *l)
{
    int fd = accept(l->fd, NULL, NULL);
    return fd < 0 ? NULL : wrap(fd);
}

plat_sock *plat_tcp_connect(const char *host, int port)
{
    struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *res;
    char ps[16];
    snprintf(ps, sizeof ps, "%d", port);
    if (getaddrinfo(host, ps, &hints, &res) != 0) return NULL;
    int fd = socket(res->ai_family, res->ai_socktype, 0);
    if (fd < 0 || connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        if (fd >= 0) close(fd);
        freeaddrinfo(res);
        return NULL;
    }
    freeaddrinfo(res);
    return wrap(fd);
}

int plat_tcp_recv(plat_sock *s, void *buf, size_t n)
{
    ssize_t r = recv(s->fd, buf, n, 0);
    if (r > 0) return (int)r;
    if (r == 0) return -1;
    return (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? 0 : -1;
}

int plat_tcp_send(plat_sock *s, const void *buf, size_t n)
{
    const char *p = buf;
    int spins = 0;
    while (n) {
        ssize_t w = send(s->fd, p, n, MSG_NOSIGNAL);
        if (w > 0) { p += w; n -= (size_t)w; spins = 0; continue; }
        if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            struct pollfd pf = { s->fd, POLLOUT, 0 };
            if (poll(&pf, 1, 100) <= 0 && ++spins > 20) return -1;   /* client bloccato: lo scartiamo */
            continue;
        }
        return -1;
    }
    return 0;
}

void plat_tcp_close(plat_sock *s)
{
    if (!s) return;
    close(s->fd);
    free(s);
}

int plat_tcp_wait(plat_sock **socks, int n, int timeout_ms, int *ready)
{
    struct pollfd pf[64];
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { pf[i].fd = socks[i]->fd; pf[i].events = POLLIN; pf[i].revents = 0; }
    int r = poll(pf, (nfds_t)n, timeout_ms);
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        ready[i] = r > 0 && (pf[i].revents & (POLLIN | POLLHUP | POLLERR)) != 0;
        cnt += ready[i];
    }
    return cnt;
}
