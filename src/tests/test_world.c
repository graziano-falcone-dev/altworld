/* test_world.c - risorse del mondo: alberi spontanei (secchi, humus, rinnovo, querce secolari con livello
 * minimo), rocce con minerali, ricrescita a timer, forza per le azioni faticose, raffinazione al banco e al forno.
 * uso: test_world <socket-mariadb-di-prova> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../rules/life.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static void pump(cnet *c, int ms) { for (int t = 0; t < ms; t += 10) cn_pump(c, 10); }

static int req(cnet *c, const char *line)
{
    cn_clear_reply(c);
    cn_send(c, line);
    for (int t = 0; t < 2000; t += 10) {
        cn_pump(c, 10);
        if (cn_last_ok(c, NULL, NULL)) return 1;
        if (cn_last_error(c)[0]) return 0;
    }
    return 0;
}

/* ACTION e attesa di un evento con quel prefisso (copiato in out) o di un errore. */
static int action_ev(cnet *c, int dir, const char *ev, char *out, size_t n)
{
    cn_clear_reply(c);
    cn_action(c, dir);
    for (int t = 0; t < 1500; t += 10) {
        cn_pump(c, 10);
        char b[128];
        while (cn_pop_event(c, b, sizeof b))
            if (strncmp(b, ev, strlen(ev)) == 0) { if (out) snprintf(out, n, "%s", b); return 1; }
        if (cn_last_error(c)[0]) return 0;
    }
    return 0;
}

static int wait_res(cnet *c, int gx, int gy, int present, int stage, int ms)
{
    for (int t = 0; t < ms; t += 20) {
        const cn_res *r = cn_res_at(c, gx, gy);
        if (r && r->present == present && (stage < 0 || r->stage == stage)) return 1;
        pump(c, 20);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256], q[600], ev[128];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_world") == 0 && db_exec(db, "CREATE DATABASE altworld_t_world") == 0 &&
          db_exec(db, "USE altworld_t_world") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* alice nasce in (10,12): roccia sopra, albero secco sotto, quercia secolare sotto l'albero, forno a sinistra,
     * banco (gia' nel seed) a destra; lontano un albero in humus e uno da rinnovare */
    long long now = (long long)plat_time_unix();
    snprintf(q, sizeof q,
             "INSERT INTO resources (gx, gy, kind, planted, respawn_s) VALUES "
             "(10, 11, 'roccia', 0, 1), (10, 13, 'albero', %lld, 6), (10, 14, 'quercia', %lld, 1), "
             "(20, 20, 'albero', %lld, 1), (21, 20, 'albero', %lld, 1)",
             now - 55 * TREE_YEAR_S, now - 150 * TREE_YEAR_S, now - 65 * TREE_YEAR_S, now - 75 * TREE_YEAR_S);
    CHECK(db_exec(db, q) == 0 && db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('forno', 3, 1, 9, 12)") == 0,
          "risorse e forno");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.move_ticks = 1; sc.clock_s = 1; sc.strength_actions = 2;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_world");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    cnet *c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "alice");
    if (!c) goto out;
    pump(c, 200);
    db_character ch;
    CHECK(db_character_load(db, "alice", &ch) == 1, "personaggio");
    const cn_actor *me = cn_actor_by_id(c, cn_self(c));
    CHECK(me && me->gx == 10 && me->gy == 12, "alice tra le risorse");

    /* stadi calcolati dall'eta' */
    const cn_res *r = cn_res_at(c, 10, 13);
    CHECK(r && r->present && r->stage == TREE_ST_DRY, "albero di 55 anni: secco");
    r = cn_res_at(c, 10, 14);
    CHECK(r && r->stage == TREE_ST_ANCIENT, "quercia di 150 anni: secolare");
    r = cn_res_at(c, 20, 20);
    CHECK(r && r->stage == TREE_ST_HUMUS, "albero di 65 anni: humus");
    r = cn_res_at(c, 21, 20);
    CHECK(r && r->stage == TREE_ST_YOUNG, "a 70 anni dall'humus nasce un albero nuovo");

    int str0, agi, dex, intel, luck; long steps;
    CHECK(cn_stats(c, &str0, &agi, &dex, &intel, &luck, &steps) == 0, "statistiche iniziali");

    /* taglio dell'albero secco: legna secca, poi il ceppo */
    CHECK(action_ev(c, LG_DIR_DOWN, "GATHER:dry_wood:3", NULL, 0), "legna secca");
    CHECK(wait_res(c, 10, 13, 0, -1, 1000), "albero tagliato");
    /* scavo della roccia: pietra sempre, a volte minerale o gemma */
    CHECK(action_ev(c, LG_DIR_UP, "MINE:stone:", ev, sizeof ev), "scavo");
    CHECK(wait_res(c, 10, 11, 0, -1, 1000), "roccia esaurita");
    int str1;
    pump(c, 100);
    CHECK(cn_stats(c, &str1, &agi, &dex, &intel, &luck, &steps) == 0 && str1 == str0 + 1, "due azioni faticose: +1 forza");
    int lv; long pt;
    CHECK(cn_skill(c, "woodcutting", &lv, &pt) == 0 && pt == 1 && cn_skill(c, "mining", &lv, &pt) == 0 && pt == 1,
          "abilita' di taglio e scavo");
    CHECK(db_inv_get(db, ch.id, "stone") >= 1 && db_inv_get(db, ch.id, "dry_wood") == 3, "inventario delle risorse");

    /* la roccia ricompare dopo il timer; scavo di nuovo */
    CHECK(wait_res(c, 10, 11, 1, -1, 3000), "la roccia ricompare");
    CHECK(action_ev(c, LG_DIR_UP, "MINE:stone:", NULL, 0), "secondo scavo");

    /* quercia secolare: serve livello 50 di taglio. Alice scende sul ceppo (l'albero non ricresce sotto di lei) */
    cn_move(c, LG_DIR_DOWN);
    pump(c, 300);
    me = cn_actor_by_id(c, cn_self(c));
    CHECK(me && me->gx == 10 && me->gy == 13, "sul ceppo");
    CHECK(!action_ev(c, LG_DIR_DOWN, "GATHER", NULL, 0) && strstr(cn_last_error(c), "livello 50"), "quercia: livello 50");
    db_skill_save(db, ch.id, "woodcutting", 50, 0);
    CHECK(action_ev(c, LG_DIR_DOWN, "GATHER:wood:6", NULL, 0), "quercia secolare tagliata");
    pump(c, 5000);                                /* oltre il timer di 6 s dal taglio */
    r = cn_res_at(c, 10, 13);
    CHECK(r && !r->present, "l'albero non ricresce sotto il personaggio");
    cn_move(c, LG_DIR_UP);
    pump(c, 300);
    CHECK(wait_res(c, 10, 13, 1, TREE_ST_YOUNG, 9000), "liberato il riquadro, ricresce un albero giovane");

    /* raffinazione: banco a destra, forno a sinistra */
    db_inv_add(db, ch.id, "raw_hide", 1);
    db_inv_add(db, ch.id, "ore_copper", 4);
    db_inv_add(db, ch.id, "ore_zinc", 2);
    CHECK(!req(c, "REFINE unobtainium") && strstr(cn_last_error(c), "sconosciuta"), "ricetta sconosciuta");
    CHECK(req(c, "REFINE leather") && req(c, "REFINE strips"), "pelliccia -> cuoio -> strisce");
    CHECK(db_inv_get(db, ch.id, "strips") == 5 && db_inv_get(db, ch.id, "leather") == 0, "5 strisce da un cuoio");
    CHECK(!req(c, "REFINE strips") && strstr(cn_last_error(c), "insufficienti"), "cuoio finito");
    CHECK(req(c, "REFINE ingot_copper") && req(c, "REFINE ingot_copper") && req(c, "REFINE ingot_zinc"), "fusione minerali");
    CHECK(req(c, "REFINE ingot_brass"), "ottone = rame + zinco");
    CHECK(db_inv_get(db, ch.id, "ingot_copper") == 1 && db_inv_get(db, ch.id, "ingot_zinc") == 0 &&
          db_inv_get(db, ch.id, "ingot_brass") == 1, "leghe nell'inventario");
    cn_move(c, LG_DIR_RIGHT);                       /* bloccato dal banco: resta in (10,12) */
    cn_move(c, LG_DIR_DOWN);
    pump(c, 300);
    me = cn_actor_by_id(c, cn_self(c));
    CHECK(me && me->gy == 12, "il nuovo albero blocca il passo");
out:
    cn_close(c);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "mondo: %d FALLITI\n" : "mondo: OK\n", fails);
    return fails != 0;
}
