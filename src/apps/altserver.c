/* altserver.c - server dedicato (senza grafica). uso: altserver [config/server.cfg] */
#include <stdio.h>
#include <signal.h>
#include "../server/server.h"

static server *g_srv;
static void on_sig(int s) { (void)s; if (g_srv) server_stop(g_srv); }

int main(int argc, char **argv)
{
    config cfg = { .n = 0 };
    server_config sc;
    server_config_defaults(&sc);
    if (argc < 2) plat_chdir_app_root(argv[0], "config/server.cfg");
    const char *path = argc > 1 ? argv[1] : "config/server.cfg";
    if (cfg_load(&cfg, path) != 0) fprintf(stderr, "config %s non trovata: uso i default\n", path);
    server_config_from(&sc, &cfg);

    char err[256];
    g_srv = server_create(&sc, err, sizeof err);
    if (!g_srv) { fprintf(stderr, "avvio fallito: %s\n", err); return 1; }
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
    printf("altserver in ascolto sulla porta %d\n", server_port(g_srv));
    fflush(stdout);
    server_run(g_srv);
    server_destroy(g_srv);
    return 0;
}
