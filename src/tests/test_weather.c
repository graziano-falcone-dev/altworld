/* test_weather.c - meteo reale: richiesta HTTP a un finto servizio Open-Meteo locale e CLOCK ai client.
 * uso: test_weather <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../server/wxfetch.h"
#include "../rules/life.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static plat_sock *fake;
static volatile int served, fake_stop;
static char last_req[1024];

/* Finto servizio: risponde come Open-Meteo con weather_code 61 (pioggia). */
static void *fake_http(void *p)
{
    (void)p;
    while (!fake_stop) {
        int ready = 0;
        plat_tcp_wait(&fake, 1, 50, &ready);
        if (!ready) continue;
        plat_sock *c = plat_tcp_accept(fake);
        if (!c) continue;
        char buf[1024];
        size_t got = 0;
        buf[0] = 0;                                 /* chiudere senza aver letto tutto manda un RST */
        for (int t = 0; t < 100 && !strstr(buf, "\r\n\r\n"); t++) {
            int r = plat_tcp_recv(c, buf + got, sizeof buf - 1 - got);
            if (r > 0) got += (size_t)r;
            buf[got] = 0;
            if (r <= 0) plat_sleep_ms(10);
        }
        snprintf(last_req, sizeof last_req, "%s", buf);
        static const char body[] = "{\"latitude\":45.46,\"current_units\":{\"time\":\"iso8601\",\"weather_code\":\"wmo code\"},"
                                   "\"current\":{\"time\":\"2026-11-16T10:00\",\"weather_code\":61}}";
        char resp[512];
        int n = snprintf(resp, sizeof resp, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n"
                         "Connection: close\r\n\r\n%s", strlen(body), body);
        plat_tcp_send(c, resp, (size_t)n);
        plat_tcp_close(c);
        served++;
    }
    return NULL;
}

static void *run(void *p) { server_run(p); return NULL; }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    int hport = 0;
    fake = plat_tcp_listen_on("127.0.0.1", 0, &hport);
    CHECK(fake != NULL, "finto servizio");
    if (!fake) return 1;
    plat_thread *ft = plat_thread_create(fake_http, NULL);

    char path[192], body[1024];
    wx_openmeteo_path("45.46", "9.19", path, sizeof path);
    CHECK(!strcmp(path, "/v1/forecast?latitude=45.46&longitude=9.19&current=weather_code"), "percorso Open-Meteo");
    CHECK(wx_http_get("127.0.0.1", hport, path, 3000, body, sizeof body) == 200 && strstr(body, "\"weather_code\":61"),
          "GET HTTP");
    CHECK(strstr(last_req, "GET /v1/forecast?latitude=45.46") && strstr(last_req, "Host: 127.0.0.1"), "richiesta corretta");
    CHECK(wx_fetch_code("127.0.0.1", hport, path, 3000) == 61, "codice WMO dal servizio");
    CHECK(wx_fetch_code("127.0.0.1", 1, path, 1000) == -1, "servizio irraggiungibile");

    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_weather") == 0 && db_exec(db, "CREATE DATABASE altworld_t_weather") == 0 &&
          db_exec(db, "USE altworld_t_weather") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.port = 0; sc.tick_ms = 20; sc.clock_s = 1;
    sc.weather_http = 1; sc.weather_random = 0; sc.weather_code = 0;     /* sereno finche' il servizio non risponde */
    snprintf(sc.weather_host, sizeof sc.weather_host, "127.0.0.1");
    sc.weather_port = hport;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_weather");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    cnet *c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "client");
    int h = -1, se = -1, w = -1;
    for (int t = 0; c && t < 4000 && w != WX_RAIN; t += 20) { cn_pump(c, 20); cn_clock(c, &h, &se, &w); }
    CHECK(w == WX_RAIN, "il client riceve la pioggia del servizio");
    CHECK(served >= 2, "il server ha chiesto il meteo");
    cn_close(c);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    fake_stop = 1;
    plat_thread_join(ft);
    plat_tcp_close(fake);
    printf(fails ? "meteo: %d FALLITI\n" : "meteo: OK\n", fails);
    return fails != 0;
}
