/* test_stamina.c - stamina (colpi che la consumano, "senza fiato" quando finisce, riga STA, corsa), animazioni
 * di lavoro trasmesse a tutti (WORKANIM), guarigione naturale e prede che scappano (coniglio).
 * uso: test_stamina <socket-mariadb> */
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

/* Attesa in tempo reale (pump da solo puo' girare piu' in fretta dell'orologio). */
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

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_stamina") == 0 && db_exec(db, "CREATE DATABASE altworld_t_stamina") == 0 &&
          db_exec(db, "USE altworld_t_stamina") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* alice accanto al banco (11,12), bob alla sua sinistra */
    db_character a = { 0, "alice", 10, 12, 0, 0, 0, 0 }, b = { 0, "bob", 9, 12, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &b) == 0, "personaggi");
    CHECK(db_exec(db, "INSERT INTO spawns (gx, gy, kind, count, level, respawn_s) VALUES (11, 17, 'coniglio', 1, 1, 60)") == 0,
          "coniglio");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.combat_random = 0;
    sc.stamina_attack = 40;          /* due colpi e poi senza fiato */
    sc.stamina_regen = 0;            /* niente ripresa: esito ripetibile */
    sc.hp_regen_permille = 200;      /* guarigione naturale rapida (20%/s) per provarla */
    sc.port = 0; sc.tick_ms = 20; sc.attack_ticks = 1;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_stamina");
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

    double st, mx;
    CHECK(cn_stamina(al, &st, &mx) == 0 && st == 100 && mx == 100, "stamina piena all'ingresso");
    for (int i = 0; i < 2; i++) { cn_action(al, LG_DIR_LEFT); pump(150); }
    CHECK(cn_stamina(al, &st, &mx) == 0 && st == 20, "due colpi costano 80");
    cn_clear_reply(al);
    cn_action(al, LG_DIR_LEFT);
    pump(200);
    CHECK(strstr(cn_last_error(al), "senza fiato") != NULL, "senza fiato non si colpisce");
    /* corsa: un passo di corsa costa stamina_run (2), un passo normale niente */
    cn_move(al, LG_DIR_DOWN);
    pump(200);
    CHECK(cn_stamina(al, &st, &mx) == 0 && st == 20, "camminare non stanca");
    cn_move_run(al, LG_DIR_UP, 1);
    pump(200);
    CHECK(cn_stamina(al, &st, &mx) == 0 && st == 18, "correre consuma stamina");
    double hb, hbm, hb2;
    CHECK(cn_hp(bo, &hb, &hbm) == 0 && hb < hbm, "bob ferito");

    /* lavoro al banco: bob vede l'animazione di alice */
    db_character ac;
    db_character_load(db, "alice", &ac);
    db_inv_add(db, ac.id, "rawgem_quartz", 1);
    int id, kind, dir, seen = 0;
    while (cn_work_pop(bo, &id, &kind, &dir)) {}
    CHECK(req(al, "CUTGEM quartz"), "gemma lavorata");
    pump(150);
    while (cn_work_pop(bo, &id, &kind, &dir)) if (id == cn_self(al) && kind == 2) seen = 1;
    CHECK(seen, "WORKANIM a mano visto dagli altri");

    /* guarigione naturale: niente nei primi 10 s dopo il colpo, poi la vita risale */
    wait_ms(2000);
    CHECK(cn_hp(bo, &hb2, &hbm) == 0 && hb2 == hb, "nel combattimento non si guarisce");
    wait_ms(9500);
    CHECK(cn_hp(bo, &hb2, &hbm) == 0 && hb2 > hb, "fuori dal combattimento la vita risale");

    /* preda: il coniglio scappa da chi si avvicina e non attacca */
    for (int i = 0; i < 3; i++) { cn_move(al, LG_DIR_DOWN); pump(120); }
    const cn_actor *me = cn_actor_by_id(al, cn_self(al)), *rb = find_kind(al, "mob_coniglio");
    double ha = 0, ham, ha2;
    int fled = 0;
    cn_hp(al, &ha, &ham);
    /* tre avvicinamenti: alla misura puo' essere gia' lontano, o chiuso in un angolo. Brucando non va mai oltre 4
     * riquadri da casa (11,17): se lo si trova piu' in la' e' perche' e' scappato. */
    for (int k = 0; k < 3 && me && rb && !fled; k++) {
        for (int t = 0; t < 40 && me && rb && abs(rb->gx - me->gx) + abs(rb->gy - me->gy) > 2; t++) {
            int dx = rb->gx - me->gx, dy = rb->gy - me->gy;
            cn_move(al, abs(dx) > abs(dy) ? (dx > 0 ? LG_DIR_RIGHT : LG_DIR_LEFT) : (dy > 0 ? LG_DIR_DOWN : LG_DIR_UP));
            pump(80);
            me = cn_actor_by_id(al, cn_self(al)); rb = find_kind(al, "mob_coniglio");
        }
        if (!me || !rb) break;
        if (abs(rb->gx - 11) > 4 || abs(rb->gy - 17) > 4) { fled = 1; break; }
        int d0 = abs(rb->gx - me->gx) + abs(rb->gy - me->gy);
        for (int t = 0; t < 15 && me && rb && !fled; t++) {       /* entro 3 s si allontana */
            wait_ms(200);
            rb = find_kind(al, "mob_coniglio");
            me = cn_actor_by_id(al, cn_self(al));
            fled = rb && me && abs(rb->gx - me->gx) + abs(rb->gy - me->gy) > d0;
        }
        if (!fled && me && rb) printf("  tentativo %d: distanza %d, io %d,%d coniglio %d,%d\n", k + 1, d0, me->gx, me->gy, rb->gx, rb->gy);
    }
    CHECK(me && rb, "coniglio visibile");
    if (me && rb) {
        CHECK(fled, "il coniglio scappa");
        CHECK(cn_hp(al, &ha2, &ham) == 0 && ha2 >= ha, "il coniglio non attacca");
    }

out:
    for (int i = 0; i < 2; i++) if (all[i]) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf("stamina: %s\n", fails ? "FAIL" : "OK");
    return fails ? 1 : 0;
}
