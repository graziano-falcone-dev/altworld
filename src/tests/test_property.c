/* test_property.c - proprieta' private: ingresso controllato, chiavi fisiche consegnate e revocate dal
 * proprietario, guardiano con parola d'ordine (x1000 su HP e scudo). uso: test_property <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }

static cnet *all[3];
static void pump(int ms) { for (int t = 0; t < ms; t += 10) for (int i = 0; i < 3; i++) if (all[i]) cn_pump(all[i], 3); }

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

static const cn_actor *me(cnet *c) { return cn_actor_by_id(c, cn_self(c)); }

/* passo: ritorna 1 se la posizione e' cambiata */
static int step(cnet *c, int dir)
{
    const cn_actor *a = me(c);
    int x = a->gx, y = a->gy;
    cn_clear_reply(c);
    cn_move(c, dir);
    for (int t = 0; t < 600; t += 10) {
        pump(10);
        a = me(c);
        if (a->gx != x || a->gy != y) return 1;
        if (cn_last_error(c)[0]) return 0;
    }
    return 0;
}

static const cn_prop *prop1(cnet *c)
{
    cn_request_props(c);
    for (int t = 0; t < 2000 && !cn_props_ready(c); t += 10) pump(10);
    for (int i = 0; i < cn_prop_count(c); i++) if (cn_prop_at(c, i)->id == 1) return cn_prop_at(c, i);
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256], b[96];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_property") == 0 && db_exec(db, "CREATE DATABASE altworld_t_property") == 0 &&
          db_exec(db, "USE altworld_t_property") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* personaggi gia' esistenti in posizioni note; la casa con porta (10,10) e' di alice */
    db_character a = { 0, "alice", 10, 11, 0, 0, 0, 0 }, bo = { 0, "bob", 12, 11, 0, 0, 0, 0 }, ca = { 0, "carol", 13, 11, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &bo) == 0 && db_character_save(db, &ca) == 0, "personaggi");
    snprintf(b, sizeof b, "INSERT INTO properties (id, name, owner_id) VALUES (1, 'casa1', %d)", a.id);
    CHECK(db_exec(db, b) == 0 && db_exec(db, "INSERT INTO property_cells (gx, gy, property_id) VALUES (10, 10, 1)") == 0 &&
          db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('taverna', 3, 1, 9, 11)") == 0, "casa");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;
    sc.price_mercenary = sc.price_slave = 0;     /* i prezzi si provano in test_pvp */            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.move_ticks = 1;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_property");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    cnet *alice = all[0] = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    cnet *bob = all[1] = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    cnet *carol = all[2] = cn_connect("127.0.0.1", port, "carol", err, sizeof err);
    CHECK(alice && bob && carol, "tre giocatori");
    if (!alice || !bob || !carol) goto out;
    pump(200);
    CHECK(me(alice)->gx == 10 && me(alice)->gy == 11 && me(bob)->gx == 12 && me(carol)->gx == 13, "posizioni iniziali");

    /* il proprietario assolda il futuro guardiano ed entra (porta: il primo contatto la apre) */
    CHECK(req(alice, "HIRE mercenary golia"), "golia assoldato");
    int golia = 0;
    sscanf(cn_last_ok_text(alice), "HIRE %d", &golia);
    step(alice, LG_DIR_UP);
    pump(200);
    CHECK(step(alice, LG_DIR_UP) && me(alice)->gx >= 26, "il proprietario entra senza chiave");

    /* bob senza chiave resta fuori */
    CHECK(step(bob, LG_DIR_LEFT) && step(bob, LG_DIR_LEFT), "bob davanti alla porta");
    CHECK(!step(bob, LG_DIR_UP) && strstr(cn_last_error(bob), "chiave"), "senza chiave non si entra");
    CHECK(!req(bob, "GIVEKEY 1 bob") && strstr(cn_last_error(bob), "proprietario"), "solo il proprietario da' le chiavi");
    CHECK(!req(alice, "GIVEKEY 1 nessuno") && strstr(cn_last_error(alice), "sconosciuto"), "destinatario sconosciuto");
    CHECK(!req(alice, "GIVEKEY 7 bob") && strstr(cn_last_error(alice), "sconosciuta"), "proprieta' sconosciuta");
    CHECK(req(alice, "GIVEKEY 1 bob"), "chiave consegnata");
    pump(100);
    CHECK(cn_event_seen(bob, "KEY:1"), "bob riceve la chiave");
    const cn_prop *p = prop1(bob);
    CHECK(p && !p->mine && p->has_key, "bob vede la proprieta' di cui ha la chiave");
    CHECK(step(bob, LG_DIR_UP) && me(bob)->gx >= 26, "con la chiave bob entra");

    /* guardiano con parola d'ordine */
    snprintf(b, sizeof b, "GUARD 1 %d apriti_sesamo", golia);
    CHECK(req(alice, b), "golia fa la guardia");
    p = prop1(alice);
    CHECK(p && p->mine && p->guardian_npc == golia && p->guardian_hp == 30000 && p->guardian_shield == 20000,
          "guardiano: HP e scudo x1000");
    {
        cn_menu_act acts[16];
        cn_request_npcs(alice);
        for (int t = 0; t < 2000 && !cn_npcs_ready(alice); t += 10) pump(10);
        int na = p ? cn_prop_actions(alice, p, acts, 16) : 0, give = 0, guard = 0, ung = 0;
        char w[48];
        snprintf(w, sizeof w, "GUARD 1 %d", golia);
        for (int i = 0; i < na; i++) {
            give |= !strcmp(acts[i].cmd, "GIVEKEY 1") && acts[i].needs_text;
            guard |= !strcmp(acts[i].cmd, w) && acts[i].needs_text;
            ung |= !strcmp(acts[i].cmd, "UNGUARD 1");
        }
        CHECK(give && guard && ung, "menu del proprietario: chiavi, guardiano con parola, togli guardiano");
        const cn_prop *pb = prop1(bob);
        na = pb ? cn_prop_actions(bob, pb, acts, 16) : 0;
        CHECK(na == 1 && !strcmp(acts[0].cmd, "PASSWORD 1") && acts[0].needs_text, "chi ha la chiave: solo la parola d'ordine");
    }
    CHECK(req(alice, "GIVEKEY 1 carol"), "chiave a carol");
    for (int i = 0; i < 3; i++) step(carol, LG_DIR_LEFT);
    CHECK(me(carol)->gx == 10 && me(carol)->gy == 11, "carol davanti alla porta");
    CHECK(!step(carol, LG_DIR_UP) && strstr(cn_last_error(carol), "parola"), "la chiave non basta col guardiano");
    CHECK(!req(carol, "PASSWORD 1 sbagliata") && strstr(cn_last_error(carol), "sbagliata"), "parola sbagliata");
    CHECK(req(carol, "PASSWORD 1 apriti_sesamo"), "parola giusta");
    CHECK(step(carol, LG_DIR_UP) && me(carol)->gx >= 26, "carol entra");

    /* revoca: la chiave sparisce dall'inventario di bob */
    db_character cb;
    db_character_load(db, "bob", &cb);
    CHECK(db_inv_get(db, cb.id, "key_1") == 1, "bob ha la chiave");
    CHECK(req(alice, "REVOKEKEY 1 bob") && db_inv_get(db, cb.id, "key_1") == 0, "chiave revocata");

    /* congedo del guardiano: la proprieta' torna senza guardia */
    snprintf(b, sizeof b, "DISMISS %d", golia);
    CHECK(req(alice, b), "congedo di golia");
    p = prop1(alice);
    CHECK(p && p->guardian_npc == 0, "senza guardiano");
out:
    for (int i = 0; i < 3; i++) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "proprieta': %d FALLITI\n" : "proprieta': OK\n", fails);
    return fails != 0;
}
