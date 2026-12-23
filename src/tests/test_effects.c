/* test_effects.c - cibo e pozioni (raffinazione al fuoco e all'alambicco, cura, buff che scadono, carico che
 * segue la forza), veleno dal mob con durata ridotta dall'intelletto, antidoto. uso: test_effects <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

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

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_effects") == 0 && db_exec(db, "CREATE DATABASE altworld_t_effects") == 0 &&
          db_exec(db, "USE altworld_t_effects") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    CHECK(db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('fuoco', 3, 1, 9, 12), "
                      "('alambicco', 3, 1, 10, 13)") == 0, "fuoco e alambicco");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.buff_time_pct = 2;          /* 60 s -> 1,2 s */
    sc.player_hp = 1000; sc.mob_vote_ms = 300; sc.vote_window_ms = 100;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_effects");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    cnet *c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "alice");
    if (!c) goto out;
    cn_set_auto_vote(c, 1);
    pump(c, 200);
    db_character ch;
    CHECK(db_character_load(db, "alice", &ch) == 1, "personaggio");
    db_inv_add(db, ch.id, "fruit_pomodoro", 2);
    db_inv_add(db, ch.id, "fruit_carota", 2);
    db_inv_add(db, ch.id, "fruit_pannocchia", 2);
    db_inv_add(db, ch.id, "stone", 1);
    db_inv_add(db, ch.id, "fruit_cavolo", 1);
    db_inv_add(db, ch.id, "humus", 1);

    /* comandi del pannello inventario del client */
    db_inv_add(db, ch.id, "seed_pomodoro", 1);
    db_inv_add(db, ch.id, "rawgem_big_ruby", 1);
    int sword = db_item_create(db, ch.id, "sword", "copper", 1), bag = db_item_create(db, ch.id, "bag", "leather", 1);
    cn_request_inventory(c);
    for (int t = 0; t < 2000 && !cn_inventory_ready(c); t += 10) pump(c, 10);
    int found = 0;
    char cmd[64], want[48];
    for (int e = 0; e < cn_inv_count(c) + cn_item_count(c); e++) {
        int has = cn_entry_command(c, e, LG_DIR_LEFT, cmd, sizeof cmd);
        const char *nm = e < cn_inv_count(c) ? cn_inv_at(c, e, NULL) : NULL;
        const cn_item *it = nm ? NULL : cn_item_at(c, e - cn_inv_count(c));
        if (nm && !strcmp(nm, "fruit_carota")) found += has && !strcmp(cmd, "USE fruit_carota");
        if (nm && !strcmp(nm, "seed_pomodoro")) found += has && !strcmp(cmd, "SOW 3 pomodoro");
        if (nm && !strcmp(nm, "rawgem_big_ruby")) found += has && !strcmp(cmd, "CUTGEM star_ruby");
        if (nm && !strcmp(nm, "stone")) found += !has;
        snprintf(want, sizeof want, "EQUIP %d", sword);
        if (it && it->id == sword) found += has && !strcmp(cmd, want);
        if (it && it->id == bag) found += !has;
    }
    CHECK(found == 6, "comandi del pannello: usa, semina, taglia, indossa; nessuno per pietra e borsa");
    CHECK(!cn_entry_command(c, 999, 0, cmd, sizeof cmd), "voce inesistente");
    {
        static char work[128][40];
        int nw = cn_work_list(work, 128), z = 0, cr = 0, by = 0;
        for (int i = 0; i < nw; i++) {
            z |= !strcmp(work[i], "REFINE zuppa"); cr |= !strcmp(work[i], "CRAFT sword copper");
            by |= !strcmp(work[i], "BUY rescue_stone");
        }
        CHECK(z && cr && by, "elenco dei lavori: raffinazioni, costruzioni e mercante");
    }

    CHECK(!req(c, "USE stone") && strstr(cn_last_error(c), "non si consuma"), "la pietra non si mangia");
    CHECK(!req(c, "USE fruit_melo") && strstr(cn_last_error(c), "non ne hai"), "frutto assente");
    CHECK(req(c, "REFINE zuppa"), "zuppa al fuoco");
    CHECK(req(c, "REFINE pozione_forza") && req(c, "REFINE antidoto"), "pozione e antidoto all'alambicco");

    double w, cap0, cap, bonus;
    CHECK(cn_load(c, &w, &cap0, &bonus) == 0, "carico iniziale");
    CHECK(req(c, "USE pozione_forza") && cn_buff(c, "strength") == 5, "pozione: +5 forza");
    pump(c, 100);
    CHECK(cn_load(c, &w, &cap, &bonus) == 0 && cap == cap0 + 5, "il carico segue la forza con il buff");
    CHECK(req(c, "USE zuppa") && cn_buff(c, "strength") == 5, "la zuppa rinnova senza sommare");
    CHECK(req(c, "USE fruit_carota") && cn_buff(c, "agility") == 1, "carota: +1 agilita'");
    pump(c, 2000);
    CHECK(cn_buff(c, "agility") == 0, "il buff della carota scade (1,2 s)");
    CHECK(db_inv_get(db, ch.id, "fruit_carota") == 0, "consumata");

    /* veleno: il ragno colpisce; la durata base 8 s scende di 0,3 s con 10 di intelletto */
    db_exec(db, "INSERT INTO spawns (gx, gy, kind, count, level, respawn_s) VALUES (13, 12, 'ragno', 1, 1, 60)");
    cn_close(c);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "riavvio con il ragno");
    if (!srv) return 1;
    th = plat_thread_create(run, srv);
    c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "alice rientra");
    if (!c) goto out;
    cn_set_auto_vote(c, 1);
    int poisoned = 0;
    for (int t = 0; t < 15000 && !poisoned; t += 20) { pump(c, 20); poisoned = !strcmp(cn_dot(c), "poison"); }
    CHECK(poisoned, "avvelenata dal ragno");
    double hp0, hp1, mx;
    cn_hp(c, &hp0, &mx);
    pump(c, 2100);
    cn_hp(c, &hp1, &mx);
    CHECK(hp1 < hp0, "il veleno toglie vita al secondo");
    CHECK(req(c, "USE antidoto") && !cn_dot(c)[0], "l'antidoto cura il veleno");
out:
    cn_close(c);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "effetti: %d FALLITI\n" : "effetti: OK\n", fails);
    return fails != 0;
}
