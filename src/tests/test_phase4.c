/* test_phase4.c - database, server autoritativo TCP, due client, persistenza.
 * uso: test_phase4 <socket-mariadb-di-prova> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }

static void pump_all(cnet *a, cnet *b, int ms)
{
    for (int t = 0; t < ms; t += 10) {
        if (a) cn_pump(a, 5);
        if (b) cn_pump(b, 5);
    }
}

/* attende che l'attore id, visto da c, sia in (x,y) */
static int wait_pos(cnet *c, cnet *other, int id, int x, int y, int ms)
{
    for (int t = 0; t < ms; t += 10) {
        pump_all(c, other, 10);
        const cn_actor *a = cn_actor_by_id(c, id);
        if (a && a->gx == x && a->gy == y) return 1;
    }
    return 0;
}

static int step(cnet *me, cnet *other, int dir, int ex, int ey)
{
    cn_move(me, dir);
    return wait_pos(me, other, cn_self(me), ex, ey, 1000);
}

/* attende la risposta (OK o ERR) all'ultimo comando: niente attese fisse, il disco puo' essere lento */
static void wait_reply(cnet *c)
{
    for (int t = 0; t < 3000 && !cn_last_ok(c, NULL, NULL) && !cn_last_error(c)[0]; t += 10) pump_all(c, NULL, 10);
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s socket\n", argv[0]); return 2; }
    char err[256];

    /* database di prova pulito + schema + dati */
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "connessione admin al database di prova");
    if (!db) { printf("%s\n", err); return 1; }
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_phase4") == 0, "drop");
    CHECK(db_exec(db, "CREATE DATABASE altworld_t_phase4 CHARACTER SET utf8mb4") == 0, "create database");
    CHECK(db_exec(db, "USE altworld_t_phase4") == 0, "use");
    CHECK(db_exec_file(db, "data/database/schema.sql") == 0, "schema.sql");
    CHECK(db_exec_file(db, "data/database/seed_test.sql") == 0, "seed_test.sql");
    if (fails) { printf("%s\n", db_error(db)); return 1; }
    db_close(db);

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.move_ticks = 1;
    sc.agility_steps = 2; sc.clock_s = 1; sc.weather_code = 61; sc.weather_random = 0;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    sc.db_pass[0] = 0;
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_phase4");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);

    cnet *alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    CHECK(alice != NULL, "alice si collega");
    cnet *bob = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    CHECK(bob != NULL, "bob si collega");
    if (!alice || !bob) goto out;
    CHECK(cn_connect("127.0.0.1", port, "alice", err, sizeof err) == NULL && strstr(err, "gia'"), "nome duplicato rifiutato");
    CHECK(cn_connect("127.0.0.1", port, "x;drop", err, sizeof err) == NULL, "nome non valido rifiutato");

    pump_all(alice, bob, 200);
    int ida = cn_self(alice), idb = cn_self(bob);
    CHECK(ida != idb && ida && idb, "id distinti");
    CHECK(cn_actor_count(alice) == 2 && cn_actor_count(bob) == 2, "i due client vedono entrambi i giocatori");

    /* passo libero: il server aggiorna e propaga all'altro client */
    CHECK(step(alice, bob, LG_DIR_UP, 10, 11), "alice avanza");
    CHECK(wait_pos(bob, alice, ida, 10, 11, 1000), "bob vede alice muoversi");

    /* server autoritativo: il muro statico dal database blocca, qualunque cosa chieda il client */
    CHECK(step(alice, bob, LG_DIR_LEFT, 9, 11), "passo a sinistra");
    for (int i = 0; i < 5; i++) { cn_move(alice, LG_DIR_UP); pump_all(alice, bob, 80); }
    const cn_actor *a = cn_actor_by_id(alice, ida);
    CHECK(a && a->gx == 9 && a->gy == 11, "muro (9,10) respinge i passi");
    CHECK(step(alice, bob, LG_DIR_RIGHT, 10, 11), "ritorno davanti alla porta");

    /* porta: il contatto la apre (script), l'evento arriva anche a bob */
    cn_move(alice, LG_DIR_UP);
    pump_all(alice, bob, 300);
    char ev[128];
    int got = 0;
    while (cn_pop_event(bob, ev, sizeof ev)) if (strstr(ev, "ANIM:OPEN_DOOR")) got = 1;
    CHECK(got, "bob riceve l'animazione della porta");
    a = cn_actor_by_id(alice, ida);
    CHECK(a->gx == 10 && a->gy == 11, "la porta chiusa non si attraversa al primo contatto");

    /* attraversamento: entrata1 teletrasporta nell'interno (seconda mappa) */
    CHECK(step(alice, bob, LG_DIR_UP, 30, 5), "teletrasporto nell'interno");
    CHECK(wait_pos(bob, alice, ida, 30, 5, 1000), "bob vede il teletrasporto");

    /* statistiche per uso: 4 passi con successo (su, sinistra... ) = +2 agilita' ogni 2 passi, abilita' walk */
    {
        int st, ag, de, in, lu; long steps;
        pump_all(alice, bob, 100);
        CHECK(cn_stats(alice, &st, &ag, &de, &in, &lu, &steps) == 0, "STATS ricevute");
        CHECK(steps >= 4 && ag >= 10 + (int)(steps / 2), "agilita' cresce con i passi");
        int lv; long pt;
        CHECK(cn_skill(alice, "walk", &lv, &pt) == 0, "SKILL walk ricevuta al login");
        int hr, se, we;
        CHECK(cn_clock(alice, &hr, &se, &we) == 0 && hr >= 0 && hr < 24 && se >= 0 && se < 4, "CLOCK ricevuto");
        CHECK(we == 3, "meteo WMO 61 = pioggia");
    }

    /* persistenza: uscita e rientro nella posizione salvata dal database */
    cn_close(alice);
    for (int t = 0; t < 2000 && cn_actor_by_id(bob, ida); t += 20) pump_all(NULL, bob, 20);
    CHECK(cn_actor_by_id(bob, ida) == NULL, "bob vede alice uscire");
    alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    CHECK(alice != NULL, "alice rientra");
    if (alice) {
        a = cn_actor_by_id(alice, cn_self(alice));
        CHECK(a && a->gx == 30 && a->gy == 5, "posizione ripristinata dal database");
        int st, ag, de, in, lu; long steps;
        pump_all(alice, bob, 100);
        CHECK(cn_stats(alice, &st, &ag, &de, &in, &lu, &steps) == 0 && steps >= 4 && ag > 10, "statistiche persistite");
        int lv; long pt;
        CHECK(cn_skill(alice, "walk", &lv, &pt) == 0 && lv == 0 && pt == steps, "xp dell'abilita' walk persistita (1 per passo)");
    }

    /* economia: cassa -> materie prime, banco di lavoro -> costruzione e fusione, tutto nel database */
    if (alice) {
        int me = cn_self(alice), idx;
        CHECK(step(alice, bob, LG_DIR_DOWN, 11, 10), "uscita dall'interno (trigger uscita1)");
        CHECK(step(alice, bob, LG_DIR_DOWN, 11, 11), "verso il banco di lavoro");
        (void)me; (void)idx;

        /* CRAFT lontano dal banco non e' possibile: il banco e' a (11,12), adiacente a (11,11): qui si puo' */
        cn_move(alice, LG_DIR_UP); pump_all(alice, NULL, 150);               /* torna a (11,10) davanti alla cassa */
        cn_clear_reply(alice);
        cn_craft(alice, "sword", "copper");
        wait_reply(alice);
        CHECK(strstr(cn_last_error(alice), "banco"), "senza banco: errore");

        cn_action(alice, LG_DIR_UP);                                          /* cassa a (11,9) */
        pump_all(alice, NULL, 200);
        cn_request_inventory(alice);
        for (int t = 0; t < 3000 && !cn_inventory_ready(alice); t += 10) cn_pump(alice, 10);
        CHECK(cn_inv_qty(alice, "ingot_copper") >= 10 && cn_inv_qty(alice, "strips") >= 10, "la cassa da' materiali");

        cn_move(alice, LG_DIR_DOWN); pump_all(alice, NULL, 150);              /* (11,11), vicino al banco */
        cn_clear_reply(alice);
        cn_craft(alice, "sword", "unobtainium");
        wait_reply(alice);
        CHECK(strstr(cn_last_error(alice), "ricetta"), "ricetta sconosciuta");

        int id1 = 0, id2 = 0, lv = 0;
        cn_clear_reply(alice); cn_craft(alice, "sword", "copper"); wait_reply(alice);
        CHECK(cn_last_ok(alice, &id1, &lv), "prima spada costruita");
        cn_clear_reply(alice); cn_craft(alice, "sword", "copper"); wait_reply(alice);
        CHECK(cn_last_ok(alice, &id2, &lv) && id2 != id1, "seconda spada costruita");
        cn_clear_reply(alice); cn_craft(alice, "sword", "copper"); wait_reply(alice);
        CHECK(strstr(cn_last_error(alice), "materiali"), "terza spada: materiali finiti");

        cn_clear_reply(alice); cn_fuse(alice, id1, id2); wait_reply(alice);
        CHECK(cn_last_ok(alice, &idx, &lv) && idx == id1 && lv == 2, "fusione: rame 1 + rame 1 = rame 2");
        cn_request_inventory(alice);
        for (int t = 0; t < 3000 && !cn_inventory_ready(alice); t += 10) cn_pump(alice, 10);
        CHECK(cn_item_count(alice) == 1 && cn_item_at(alice, 0)->level == 2, "inventario: una sola spada di livello 2");
        CHECK(cn_inv_qty(alice, "ingot_copper") == 0 && cn_inv_qty(alice, "strips") == 0, "materiali consumati");
    }
out:
    cn_close(alice);
    cn_close(bob);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    printf(fails ? "fase 4: %d FALLITI\n" : "fase 4: OK\n", fails);
    return fails != 0;
}
