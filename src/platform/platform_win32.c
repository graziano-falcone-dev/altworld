/* platform_win32.c - memoria, file, tempo, thread, rete TCP: Windows (MSYS2: MINGW32, MINGW64, UCRT64). */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <mmsystem.h>
#include <process.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "platform.h"

/* I percorsi del gioco sono relativi e ASCII; solo la cartella di partenza puo' avere accenti, percio' qui si usano
 * le funzioni "wide". */
int plat_chdir_app_root(const char *argv0, const char *marker)
{
    (void)argv0;
    wchar_t wm[260], exe[1024], probe[1300];
    if (!MultiByteToWideChar(CP_UTF8, 0, marker, -1, wm, 260)) return -1;
    if (GetFileAttributesW(wm) != INVALID_FILE_ATTRIBUTES) return 0;
    DWORD n = GetModuleFileNameW(NULL, exe, 1024);
    if (n == 0 || n >= 1024) return -1;
    for (int up = 0; up < 4; up++) {               /* cartella del programma (bin/<ambiente>), poi quelle sopra */
        wchar_t *sl = wcsrchr(exe, L'\\');
        if (!sl) return -1;
        *sl = 0;
        _snwprintf(probe, 1300, L"%ls\\%ls", exe, wm);
        probe[1299] = 0;
        if (GetFileAttributesW(probe) == INVALID_FILE_ATTRIBUTES) continue;
        if (!wcschr(exe, L'\\')) wcscat(exe, L"\\");      /* "C:" -> "C:\" (c'era una barra: il posto basta) */
        return SetCurrentDirectoryW(exe) ? 0 : -1;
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

int plat_mkdir(const char *path) { return CreateDirectoryA(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS ? 0 : -1; }

/* Niente permessi Unix: il file eredita le ACL della cartella (quelle del profilo escludono gli altri utenti). */
FILE *plat_file_create_private(const char *path)
{
    int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
    if (fd < 0) return NULL;
    FILE *f = _fdopen(fd, "wb");
    if (!f) _close(fd);
    return f;
}

/* ---- tempo ---- */
uint64_t plat_time_ms(void)
{
    LARGE_INTEGER f, c;                            /* la frequenza e' fissa e la lettura costa pochissimo */
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    uint64_t q = (uint64_t)c.QuadPart, hz = (uint64_t)f.QuadPart;
    return q / hz * 1000u + q % hz * 1000u / hz;
}

/* Non time(): con msvcrt a 32 bit time_t finisce nel 2038. */
int64_t plat_time_unix(void)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t t = (uint64_t)ft.dwHighDateTime << 32 | ft.dwLowDateTime;       /* 100 ns dal 1601 */
    return (int64_t)(t / 10000000u) - 11644473600LL;
}

/* Le attese di Windows vanno a passi di ~15 ms: con 1 ms il passo del server e i fotogrammi sono regolari. */
static BOOL CALLBACK fine_timer(PINIT_ONCE o, PVOID p, PVOID *c) { (void)o; (void)p; (void)c; timeBeginPeriod(1); return TRUE; }
static INIT_ONCE g_timer_once = INIT_ONCE_STATIC_INIT;
static void timer_init(void) { InitOnceExecuteOnce(&g_timer_once, fine_timer, NULL, NULL); }

void plat_sleep_ms(unsigned ms) { timer_init(); Sleep(ms); }

int plat_random(void *buf, size_t n)
{
    return BCryptGenRandom(NULL, buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0 ? 0 : -1;
}

/* ---- thread ---- */
struct plat_thread { HANDLE h; void *(*fn)(void *); void *arg, *ret; };
struct plat_mutex  { CRITICAL_SECTION cs; };

static unsigned __stdcall thread_main(void *p)
{
    plat_thread *t = p;
    t->ret = t->fn(t->arg);
    return 0;
}

plat_thread *plat_thread_create(void *(*fn)(void *), void *arg)
{
    plat_thread *t = malloc(sizeof *t);
    if (!t) return NULL;
    t->fn = fn; t->arg = arg; t->ret = NULL;
    t->h = (HANDLE)_beginthreadex(NULL, 0, thread_main, t, 0, NULL);
    if (!t->h) { free(t); return NULL; }
    return t;
}

void *plat_thread_join(plat_thread *t)
{
    if (!t) return NULL;
    WaitForSingleObject(t->h, INFINITE);
    CloseHandle(t->h);
    void *ret = t->ret;
    free(t);
    return ret;
}

plat_mutex *plat_mutex_create(void)
{
    plat_mutex *m = malloc(sizeof *m);
    if (m) InitializeCriticalSection(&m->cs);
    return m;
}
void plat_mutex_destroy(plat_mutex *m) { if (m) { DeleteCriticalSection(&m->cs); free(m); } }
void plat_mutex_lock(plat_mutex *m)    { EnterCriticalSection(&m->cs); }
void plat_mutex_unlock(plat_mutex *m)  { LeaveCriticalSection(&m->cs); }

/* ---- rete TCP (Winsock) ---- */
struct plat_sock { SOCKET fd; };

static BOOL CALLBACK wsa_start(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    WSADATA d;
    return WSAStartup(MAKEWORD(2, 2), &d) == 0;
}
static int net_init(void)
{
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    timer_init();
    return InitOnceExecuteOnce(&once, wsa_start, NULL, NULL) ? 0 : -1;
}

static plat_sock *wrap(SOCKET fd)
{
    plat_sock *s = malloc(sizeof *s);
    if (!s) { closesocket(fd); return NULL; }
    s->fd = fd;
    u_long nb = 1;
    ioctlsocket(fd, FIONBIO, &nb);
    BOOL one = TRUE;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    SetHandleInformation((HANDLE)fd, HANDLE_FLAG_INHERIT, 0);
    return s;
}

plat_sock *plat_tcp_listen_on(const char *addr, int port, int *bound_port)
{
    if (net_init() != 0) return NULL;
    SOCKET fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == INVALID_SOCKET) return NULL;
    /* su Windows SO_REUSEADDR lascerebbe aprire due volte la stessa porta: serve l'opposto */
    BOOL one = TRUE;
    setsockopt(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (addr && addr[0] && inet_pton(AF_INET, addr, &a.sin_addr) != 1) { closesocket(fd); return NULL; }
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 16) != 0) { closesocket(fd); return NULL; }
    if (bound_port) {
        int l = sizeof a;
        getsockname(fd, (struct sockaddr *)&a, &l);
        *bound_port = ntohs(a.sin_port);
    }
    return wrap(fd);
}

plat_sock *plat_tcp_listen(int port, int *bound_port) { return plat_tcp_listen_on(NULL, port, bound_port); }

plat_sock *plat_tcp_accept(plat_sock *l)
{
    SOCKET fd = accept(l->fd, NULL, NULL);
    return fd == INVALID_SOCKET ? NULL : wrap(fd);
}

plat_sock *plat_tcp_connect(const char *host, int port)
{
    if (net_init() != 0) return NULL;
    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    char ps[16];
    snprintf(ps, sizeof ps, "%d", port);
    if (getaddrinfo(host, ps, &hints, &res) != 0) return NULL;
    SOCKET fd = socket(res->ai_family, res->ai_socktype, 0);
    if (fd == INVALID_SOCKET || connect(fd, res->ai_addr, (int)res->ai_addrlen) != 0) {
        if (fd != INVALID_SOCKET) closesocket(fd);
        freeaddrinfo(res);
        return NULL;
    }
    freeaddrinfo(res);
    return wrap(fd);
}

int plat_tcp_recv(plat_sock *s, void *buf, size_t n)
{
    int r = recv(s->fd, buf, (int)n, 0);
    if (r > 0) return r;
    if (r == 0) return -1;
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINTR ? 0 : -1;
}

int plat_tcp_send(plat_sock *s, const void *buf, size_t n)
{
    const char *p = buf;
    int spins = 0;
    while (n) {
        int w = send(s->fd, p, (int)n, 0);
        if (w > 0) { p += w; n -= (size_t)w; spins = 0; continue; }
        int e = WSAGetLastError();
        if (w < 0 && (e == WSAEWOULDBLOCK || e == WSAEINTR)) {
            WSAPOLLFD pf = { s->fd, POLLOUT, 0 };
            if (WSAPoll(&pf, 1, 100) <= 0 && ++spins > 20) return -1;        /* client bloccato: lo scartiamo */
            continue;
        }
        return -1;
    }
    return 0;
}

void plat_tcp_close(plat_sock *s)
{
    if (!s) return;
    closesocket(s->fd);
    free(s);
}

int plat_tcp_wait(plat_sock **socks, int n, int timeout_ms, int *ready)
{
    WSAPOLLFD pf[64];
    if (n > 64) n = 64;
    if (n <= 0) { if (timeout_ms > 0) plat_sleep_ms((unsigned)timeout_ms); return 0; }   /* WSAPoll rifiuta 0 */
    for (int i = 0; i < n; i++) { pf[i].fd = socks[i]->fd; pf[i].events = POLLIN; pf[i].revents = 0; }
    int r = WSAPoll(pf, (ULONG)n, timeout_ms);
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        ready[i] = r > 0 && (pf[i].revents & (POLLIN | POLLHUP | POLLERR)) != 0;
        cnt += ready[i];
    }
    return cnt;
}
