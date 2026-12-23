/* test_inn.c - locanda: NPG del paese dagli oggetti "png_*" (locandiere fermo, cameriera che gira fra i tavoli),
 * dialogo (TALK/OFFER/TALKEND), stanza e cibo dal locandiere, riposo a letto che accelera la guarigione.
 * uso: test_inn <socket-mariadb> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static cnet *all[2];
static void pump(int ms) { for (int t = 0; t < ms; t += 10) for (int i = 0; i < 2; i++) if (all[i]) cn_pump(all[i], 2); }
static void wait_ms(int ms)
{
    uint64_t end = plat_time_ms() + (uint64_t)ms;
    while (plat_time_ms() < end) pump(20);
}

static const cn_actor *find_kind(cnet *c, const char *name)
{
    for (int i = 1; i < 4096; i++) {
        const cn_actor *a = cn_actor_by_id(c, i);
        if (a && !strcmp(a->name, name)) return a;
    }
    return NULL;
}

static int req(cnet *c, const char *line)
{
    cn_clear_reply(c);
    cn_send(c, line);
    for (int t = 0; t < 2000; t += 10) {
        pump(10);
        if (cn_last_ok(c, NULL, NULL)) return 1;
        if (cn_last_error(c)[0]) return 0;
    }
    return 0;
}

static void walk(cnet *c, int dir, int n) { for (int i = 0; i < n; i++) { cn_move(c, dir); pump(150); } pump(250); }

/* ACTION e attesa del dialogo completo: numero di proposte, -1 se non arriva. */
static int talk(cnet *c, int dir, char *who, char (*cmd)[48])
{
    char text[160], lab[CN_TALK_MAX][32];
    cn_action(c, dir);
    for (int t = 0; t < 1500; t += 10) {
        pump(10);
        int n = cn_talk_take(c, who, 24, text, sizeof text, cmd, lab, CN_TALK_MAX);
        if (n >= 0) return n;
    }
    return -1;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_inn") == 0 && db_exec(db, "CREATE DATABASE altworld_t_inn") == 0 &&
          db_exec(db, "USE altworld_t_inn") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* bancone (15,12) col locandiere dietro, due tavoli e la cameriera, un letto (13,14) */
    CHECK(db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES "
                      "('taverna', 3, 1, 15, 12), ('png_locandiere', 1, 0, 15, 11), ('tavolo', 3, 1, 19, 14), "
                      "('tavolo', 3, 1, 19, 17), ('png_cameriera', 1, 0, 17, 15), ('letto', 3, 1, 13, 14)") == 0,
          "locanda");
    db_character a = { 0, "alice", 10, 12, 0, 0, 0, 0 }, b = { 0, "bob", 9, 12, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &b) == 0, "personaggi");

    server_config sc;
    server_config_defaults(&sc);
    sc.combat_random = 0;
    sc.hp_regen_permille = 5;        /* 0,5%/s, a letto x6 = 3%/s */
    sc.port = 0; sc.tick_ms = 20; sc.attack_ticks = 1;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_inn");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    all[0] = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    all[1] = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    cnet *al = all[0], *bo = all[1];
    CHECK(al && bo, "due giocatori");
    if (!al || !bo) goto out;
    pump(300);

    /* NPG del paese visibili; la cameriera si muove da sola */
    const cn_actor *ke = find_kind(al, "npc_locandiere"), *wa = find_kind(al, "npc_cameriera");
    CHECK(ke && ke->gx == 15 && ke->gy == 11, "locandiere al suo posto");
    CHECK(wa != NULL, "cameriera visibile");
    int moved = 0, wx = wa ? wa->gx : 0, wy = wa ? wa->gy : 0;
    for (int t = 0; t < 40 && wa && !moved; t++) {
        wait_ms(200);
        wa = find_kind(al, "npc_cameriera");
        moved = wa && (wa->gx != wx || wa->gy != wy);
    }
    CHECK(moved, "la cameriera gira fra i tavoli");
    ke = find_kind(al, "npc_locandiere");
    CHECK(ke && ke->gx == 15 && ke->gy == 11, "il locandiere resta dietro al bancone");

    /* bob ferisce alice: la vita da recuperare a letto */
    cn_action(bo, LG_DIR_RIGHT);
    pump(200);
    double h0, hm, h1;
    CHECK(cn_hp(al, &h0, &hm) == 0 && h0 < hm, "alice ferita");

    /* al bancone: il dialogo del locandiere propone la stanza e il cibo */
    walk(al, LG_DIR_DOWN, 1);                  /* (10,13): il banco di lavoro (11,12) e' in mezzo */
    walk(al, LG_DIR_RIGHT, 5);                 /* (15,13), sotto il bancone */
    char who[24], cmd[CN_TALK_MAX][48];
    int n = talk(al, LG_DIR_UP, who, cmd);
    CHECK(n >= 3 && !strcmp(who, "locandiere"), "dialogo col locandiere");
    int has_room = 0, has_food = 0;
    for (int i = 0; i < n; i++) { has_room |= !strcmp(cmd[i], "INN room"); has_food |= !strcmp(cmd[i], "INN buy zuppa"); }
    CHECK(has_room && has_food, "stanza e zuppa fra le proposte");
    CHECK(!req(al, "INN room") && strstr(cn_last_error(al), "monete"), "senza monete niente stanza");
    db_character ac;
    db_character_load(db, "alice", &ac);
    db_inv_add(db, ac.id, "coin", 20);
    CHECK(req(al, "INN room"), "stanza presa");
    CHECK(req(al, "INN buy zuppa"), "zuppa comprata");
    CHECK(db_inv_get(db, ac.id, "coin") == 20 - sc.inn_room_price - 3 && db_inv_get(db, ac.id, "zuppa") == 1, "pagato");
    CHECK(!req(bo, "INN room") && strstr(cn_last_error(bo), "locandiere"), "lontano dal bancone non si ordina");

    /* letto: senza stanza no; con la stanza si riposa e la vita risale subito, il passo sveglia */
    walk(al, LG_DIR_LEFT, 2);                  /* (13,13), sopra il letto */
    cn_hp(al, &h0, &hm);
    cn_action(al, LG_DIR_DOWN);
    pump(200);
    CHECK(cn_resting(al), "a letto");
    wait_ms(1500);
    CHECK(cn_hp(al, &h1, &hm) == 0 && h1 > h0, "a letto si guarisce subito (senza i 10 s)");
    cn_move(al, LG_DIR_UP);
    pump(200);
    CHECK(!cn_resting(al), "un passo sveglia");
    walk(bo, LG_DIR_DOWN, 2);                  /* bob (9,14): tre passi a destra fino a (12,14), accanto al letto */
    walk(bo, LG_DIR_RIGHT, 3);
    cn_clear_reply(bo);
    cn_action(bo, LG_DIR_RIGHT);
    pump(200);
    CHECK(strstr(cn_last_error(bo), "stanza") != NULL && !cn_resting(bo), "senza stanza il letto non si usa");

out:
    for (int i = 0; i < 2; i++) if (all[i]) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf("locanda: %s\n", fails ? "FAIL" : "OK");
    return fails ? 1 : 0;
}
