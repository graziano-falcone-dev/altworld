/* test_mobs.c - mob dal database, combattimento, drop, respawn, voto distribuito, inabilita', soccorso,
 * morte definitiva dopo il timeout. uso: test_mobs <socket-mariadb-di-prova> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static void pump2(cnet *a, cnet *b, int ms) { for (int t = 0; t < ms; t += 10) { if (a) cn_pump(a, 5); if (b) cn_pump(b, 5); } }

static const cn_actor *find_mob(cnet *c)
{
    for (int i = 1; i < 4096; i++) {
        const cn_actor *a = cn_actor_by_id(c, i);
        if (a && strncmp(a->name, "mob_", 4) == 0) return a;
    }
    return NULL;
}

static int dir_to(const cn_actor *me, const cn_actor *t)
{
    int dx = t->gx - me->gx, dy = t->gy - me->gy;
    if (abs(dx) + abs(dy) != 1) return -1;
    return dx > 0 ? LG_DIR_RIGHT : dx < 0 ? LG_DIR_LEFT : dy > 0 ? LG_DIR_DOWN : LG_DIR_UP;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_mobs") == 0 && db_exec(db, "CREATE DATABASE altworld_t_mobs") == 0 &&
          db_exec(db, "USE altworld_t_mobs") == 0, "database pulito");
    CHECK(db_exec_file(db, "data/database/schema.sql") == 0, "schema");
    CHECK(db_exec_file(db, "data/database/seed_test.sql") == 0 && db_exec_file(db, "data/database/seed_mobs.sql") == 0, "seed");
    if (fails) { printf("%s\n", db_error(db)); return 1; }

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.move_ticks = 1; sc.mob_vote_ms = 300; sc.vote_window_ms = 100;
    sc.attack_ticks = 3; sc.player_hp = 30; sc.incap_override_s = 60;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_mobs");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);

    cnet *alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    cnet *bob = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    CHECK(alice && bob, "client collegati");
    if (!alice || !bob) goto out;
    cn_set_auto_vote(alice, 1);
    cn_set_auto_vote(bob, 1);
    pump2(alice, bob, 200);
    CHECK(find_mob(alice) != NULL, "il mob dal database e' visibile al client");

    /* A) combattimento: alice colpisce quando il lupo e' adiacente, fino al drop */
    int dropped = 0;
    for (int t = 0; t < 12000 && !dropped; t += 20) {
        pump2(alice, bob, 20);
        const cn_actor *me = cn_actor_by_id(alice, cn_self(alice)), *mob = find_mob(alice);
        if (me && mob) {
            int d = dir_to(me, mob);
            if (d >= 0) cn_action(alice, d);
        }
        dropped = cn_event_seen(alice, "DROP:raw_hide") > 0;
    }
    CHECK(dropped, "il mob muore e lascia la pelliccia grezza");
    CHECK(cn_event_seen(alice, "HIT:mob_lupo") >= 2, "colpi a segno registrati");
    pump2(alice, bob, 100);
    CHECK(cn_event_seen(alice, "DROP:coin") > 0, "il mob lascia monete");
    CHECK(cn_votes_sent(alice) >= 1, "il client ha partecipato al voto");
    cn_request_inventory(alice);
    for (int t = 0; t < 500 && !cn_inventory_ready(alice); t += 10) cn_pump(alice, 10);
    CHECK(cn_inv_qty(alice, "raw_hide") >= 1, "pelliccia nell'inventario (database)");

    /* B) respawn con timer del database (2 s) */
    pump2(alice, bob, 100);
    int back = 0;
    for (int t = 0; t < 6000 && !back; t += 20) { pump2(alice, bob, 20); back = find_mob(alice) != NULL; }
    CHECK(back, "il mob ricompare dopo il timer di respawn");

    /* C) alice resta ferma: il lupo la raggiunge, il voto aumenta il danno, alice va in inabilita' */
    int hit = 0, incap = 0;
    for (int t = 0; t < 20000 && !incap; t += 20) {
        pump2(alice, bob, 20);
        hit = cn_event_seen(alice, "MOBHIT:mob_lupo") > 0;
        incap = cn_incapacitated(alice);
    }
    CHECK(hit, "il mob colpisce");
    CHECK(cn_event_seen_end(alice, "MOBHIT:mob_lupo", ":0") >= 1, "attacco normale autonomo (senza voto)");
    CHECK(incap, "salute a zero: inabile");
    double cur, mx;
    CHECK(cn_hp(alice, &cur, &mx) == 0 && cur <= 0.5 && mx == 30, "HP");

    const cn_actor *a0 = cn_actor_by_id(alice, cn_self(alice));
    int ax = a0->gx, ay = a0->gy;

    /* drop: le materie prime di alice restano a terra dove e' caduta */
    pump2(alice, bob, 200);
    db_character alc;
    CHECK(db_character_load(db, "alice", &alc) == 1 && db_inv_get(db, alc.id, "raw_hide") == 0, "inventario di alice svuotato");
    CHECK(cn_event_seen(alice, "LOST:") >= 1, "alice sa di aver perso il contenuto");
    CHECK(cn_ground_at(bob, ax, ay) >= 1, "bob vede il sacco a terra");
    cn_move(alice, LG_DIR_UP);
    pump2(alice, bob, 300);
    a0 = cn_actor_by_id(alice, cn_self(alice));
    CHECK(a0->gx == ax && a0->gy == ay, "un inabile non si muove");

    /* D) soccorso da un altro giocatore con una benda */
    db_character bobc;
    CHECK(db_character_load(db, "bob", &bobc) == 1, "bob nel database");
    CHECK(db_inv_add(db, bobc.id, "bandage", 1) == 0, "benda data a bob");
    cn_move(bob, LG_DIR_LEFT);
    pump2(alice, bob, 150);
    const cn_actor *b0 = cn_actor_by_id(bob, cn_self(bob));
    CHECK(b0 && b0->gx == ax - 1, "bob si affianca ad alice");
    cn_send(bob, "RESCUE 2");                    /* la benda si usa dall'inventario: l'azione colpirebbe */
    pump2(alice, bob, 300);
    CHECK(!cn_incapacitated(alice), "alice soccorsa");
    CHECK(cn_event_seen(bob, "RESCUE:alice") >= 1, "evento di soccorso");

    /* chiunque puo' raccogliere: bob prende il sacco caduto di fronte a lui */
    cn_clear_reply(bob);
    cn_send(bob, "PICKUP 2");
    for (int t = 0; t < 5000 && !cn_last_ok(bob, NULL, NULL) && !cn_last_error(bob)[0]; t += 20) pump2(alice, bob, 20);
    pump2(alice, bob, 100);
    CHECK(strstr(cn_last_ok_text(bob), "PICKUP"), "bob raccoglie");
    CHECK(db_inv_get(db, bobc.id, "raw_hide") >= 1, "la pelliccia e' di bob");
    CHECK(cn_ground_at(alice, ax, ay) == 0 && cn_ground_at(bob, ax, ay) == 0, "il sacco sparisce per tutti");
    cn_clear_reply(bob);
    cn_send(bob, "PICKUP 2");
    for (int t = 0; t < 5000 && !cn_last_ok(bob, NULL, NULL) && !cn_last_error(bob)[0]; t += 20) pump2(alice, bob, 20);
    CHECK(strstr(cn_last_error(bob), "niente"), "niente piu' da raccogliere");

    /* E) morte definitiva: inabile da oltre 5 giorni reali con il giocatore offline */
    cn_close(alice);
    pump2(NULL, bob, 150);
    CHECK(db_exec(db, "UPDATE characters SET incap_start = UNIX_TIMESTAMP() - 6*86400, incap_days = 5 WHERE name='alice'") == 0,
          "alice inabile da 6 giorni");
    alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    CHECK(alice != NULL, "alice rientra");
    if (alice) {
        pump2(alice, bob, 200);
        int st, ag, de, in, lu; long steps;
        CHECK(cn_event_seen(alice, "DEATH:definitiva") >= 1, "morte definitiva annunciata");
        CHECK(cn_stats(alice, &st, &ag, &de, &in, &lu, &steps) == 0 && steps == 0 && ag == 10, "nuovo personaggio azzerato");
        CHECK(!cn_incapacitated(alice), "il nuovo personaggio e' vivo");
    }
out:
    cn_close(alice);
    cn_close(bob);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "mob: %d FALLITI\n" : "mob: OK\n", fails);
    return fails != 0;
}
