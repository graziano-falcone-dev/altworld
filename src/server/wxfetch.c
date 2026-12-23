/* wxfetch.c - richiesta HTTP minima per il meteo reale. */
#include <stdio.h>
#include <string.h>
#include "wxfetch.h"
#include "../platform/platform.h"
#include "../rules/life.h"

int wx_http_get(const char *host, int port, const char *path, int timeout_ms, char *out, size_t n)
{
    if (n) out[0] = 0;
    plat_sock *s = plat_tcp_connect(host, port);
    if (!s) return -1;
    char req[512];
    int rl = snprintf(req, sizeof req, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: altworld-server\r\n"
                      "Accept: application/json\r\nConnection: close\r\n\r\n", path, host);
    if (rl <= 0 || rl >= (int)sizeof req || plat_tcp_send(s, req, (size_t)rl) != 0) { plat_tcp_close(s); return -1; }
    static char buf[16384];
    size_t got = 0;
    uint64_t end = plat_time_ms() + (uint64_t)timeout_ms;
    int closed = 0;
    while (!closed && got < sizeof buf - 1 && plat_time_ms() < end) {
        int ready = 0;
        plat_tcp_wait(&s, 1, 50, &ready);
        if (!ready) continue;
        int r = plat_tcp_recv(s, buf + got, sizeof buf - 1 - got);
        if (r < 0) closed = 1;
        else got += (size_t)r;
    }
    plat_tcp_close(s);
    buf[got] = 0;
    if (!closed && got < sizeof buf - 1) return -1;          /* scaduto prima della fine */
    int status = -1;
    if (sscanf(buf, "HTTP/%*d.%*d %d", &status) != 1) return -1;
    const char *body = strstr(buf, "\r\n\r\n");
    if (body && n) snprintf(out, n, "%s", body + 4);
    return status;
}

int wx_fetch_code(const char *host, int port, const char *path, int timeout_ms)
{
    static char body[8192];
    if (wx_http_get(host, port, path, timeout_ms, body, sizeof body) != 200) return -1;
    return weather_parse_code(body);
}

void wx_openmeteo_path(const char *lat, const char *lon, char *out, size_t n)
{
    snprintf(out, n, "/v1/forecast?latitude=%s&longitude=%s&current=weather_code", lat, lon);
}
