/* test_farm.c - agricoltura nel server: giardini, semina per stagione, stadio calcolato dal tempo, raccolta una
 * volta per stagione, estrattore di semi, piante morte rimosse, persistenza al riavvio.
 * uso: test_farm <socket-mariadb-di-prova> */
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

/* ACTION e attesa di un evento o di un errore. Ritorna 1 se arriva l'evento. */
static int action_ev(cnet *c, int dir, const char *ev)
{
    cn_clear_reply(c);
    cn_event_seen(c, "");
    cn_action(c, dir);
    for (int t = 0; t < 2000; t += 10) {
        cn_pump(c, 10);
        char b[128];
        while (cn_pop_event(c, b, sizeof b)) if (strncmp(b, ev, strlen(ev)) == 0) return 1;
        if (cn_last_error(c)[0]) return 0;
    }
    return 0;
}

static void get_inventory(cnet *c)
{
    cn_request_inventory(c);
    for (int t = 0; t < 2000 && !cn_inventory_ready(c); t += 10) cn_pump(c, 10);
}

static server *start(const char *sock, plat_thread **th)
{
    char err[256];
    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.move_ticks = 1; sc.clock_s = 1;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", sock);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_farm");
    server *srv = server_create(&sc, err, sizeof err);
    if (!srv) { printf("%s\n", err); return NULL; }
    *th = plat_thread_create(run, srv);
    return srv;
}

static void stop(server *srv, plat_thread *th)
{
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256], q[300], sp[24];
    int stage;
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_farm") == 0 && db_exec(db, "CREATE DATABASE altworld_t_farm") == 0 &&
          db_exec(db, "USE altworld_t_farm") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* alice nasce in (10,12): giardino pubblico sotto, giardino privato di un altro sopra, estrattore in (9,13) */
    CHECK(db_exec(db, "INSERT INTO garden_cells (gx, gy, owner_id) VALUES (10,13,0), (10,14,0), (10,11,999)") == 0 &&
          db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('estrattore', 3, 1, 9, 13)") == 0,
          "giardini ed estrattore");

    int64_t now = plat_time_unix();
    /* una specie annuale che non si puo' seminare adesso, e una specie (con semi) matura adesso con una semina passata */
    const char *wrong = NULL, *ripe = NULL;
    int64_t ripe_off = 0;
    int np;
    const plant_species *pl = plant_list(&np);
    for (int i = 0; i < np; i++) if (!wrong && plant_can_sow(&pl[i], now) != 0) wrong = pl[i].name;
    for (int i = 0; i < np && !ripe; i++)
        for (int64_t off = 3600; off < 2 * AGRI_YEAR_S && pl[i].seed_yield > 0; off += 3600)
            if (plant_stage_at(&pl[i], now - off, now) == PLANT_RIPE &&
                plant_stage_at(&pl[i], now - off, now + 120) == PLANT_RIPE) { ripe = pl[i].name; ripe_off = off; break; }
    CHECK(wrong && ripe, "specie di prova trovate");
    if (!wrong || !ripe) return 1;

    plat_thread *th;
    server *srv = start(argv[1], &th);
    CHECK(srv != NULL, "server");
    if (!srv) return 1;
    cnet *c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "alice");
    if (!c) goto out;
    pump(c, 100);
    db_character ch;
    CHECK(db_character_load(db, "alice", &ch) == 1, "personaggio");

    CHECK(!req(c, "SOW 1 baobab") && strstr(cn_last_error(c), "sconosciuta"), "specie sconosciuta");
    CHECK(!req(c, "SOW 3 melo") && strstr(cn_last_error(c), "coltiva"), "fuori dal giardino");
    CHECK(!req(c, "SOW 0 melo") && strstr(cn_last_error(c), "altro"), "giardino privato di un altro");
    CHECK(!req(c, "SOW 1 melo") && strstr(cn_last_error(c), "seme"), "senza semi");
    db_inv_add(db, ch.id, "seed_melo", 2);
    snprintf(q, sizeof q, "seed_%s", wrong);
    db_inv_add(db, ch.id, q, 1);
    snprintf(q, sizeof q, "SOW 1 %s", wrong);
    CHECK(!req(c, q) && strstr(cn_last_error(c), "stagione"), "stagione sbagliata");
    CHECK(req(c, "SOW 1 melo"), "melo seminato (qualsiasi stagione)");
    CHECK(!req(c, "SOW 1 melo") && strstr(cn_last_error(c), "gia'"), "una pianta per riquadro");
    pump(c, 100);
    CHECK(cn_plant_at(c, 10, 13, sp, sizeof sp, &stage) == 0 && !strcmp(sp, "melo") && stage == PLANT_GROWING,
          "il client vede il melo in crescita");
    CHECK(!action_ev(c, LG_DIR_DOWN, "HARVEST") && strstr(cn_last_error(c), "matura"), "non ancora matura");
    int lv; long pt;
    CHECK(cn_skill(c, "farming", &lv, &pt) == 0 && pt == 1, "abilita' agricoltura");

    /* piante dal database: una matura (seminata nel passato) e una morta da tempo */
    snprintf(q, sizeof q, "INSERT INTO plants (gx, gy, species, owner_id, sown) VALUES (10, 14, '%s', %d, %lld), "
                          "(20, 20, 'melo', %d, %lld)", ripe, ch.id, (long long)(now - ripe_off), ch.id,
             (long long)(now - 21LL * AGRI_YEAR_S));
    CHECK(db_exec(db, q) == 0, "piante inserite");
    cn_close(c);
    stop(srv, th);

    /* riavvio: le piante vengono dal database */
    srv = start(argv[1], &th);
    CHECK(srv != NULL, "riavvio");
    if (!srv) return 1;
    c = cn_connect("127.0.0.1", server_port(srv), "alice", err, sizeof err);
    CHECK(c != NULL, "alice rientra");
    if (!c) goto out;
    pump(c, 1500);
    CHECK(cn_plant_at(c, 10, 13, sp, sizeof sp, &stage) == 0 && !strcmp(sp, "melo"), "il melo e' persistito");
    CHECK(cn_plant_at(c, 10, 14, sp, sizeof sp, &stage) == 0 && stage == PLANT_RIPE, "pianta matura");
    CHECK(cn_plant_at(c, 20, 20, NULL, 0, NULL) != 0, "il melo di 21 anni e' sparito");
    CHECK(db_exec(db, "SELECT 1") == 0, "db");

    cn_move(c, LG_DIR_DOWN);                      /* sopra al melo (le piante non bloccano), di fronte alla matura */
    pump(c, 200);
    const cn_actor *me = cn_actor_by_id(c, cn_self(c));
    CHECK(me && me->gx == 10 && me->gy == 13, "sul riquadro del melo");
    CHECK(action_ev(c, LG_DIR_DOWN, "HARVEST"), "raccolto");
    CHECK(!action_ev(c, LG_DIR_DOWN, "HARVEST") && strstr(cn_last_error(c), "stagione"), "un raccolto per stagione");
    get_inventory(c);
    snprintf(q, sizeof q, "fruit_%s", ripe);
    long fruits = cn_inv_qty(c, q);
    char seedkey[40];
    snprintf(seedkey, sizeof seedkey, "seed_%s", ripe);
    long seeds0 = cn_inv_qty(c, seedkey);
    CHECK(fruits >= 3, "frutti nell'inventario");

    /* estrattore (9,13) adiacente a (10,13) */
    snprintf(q, sizeof q, "EXTRACT %s", ripe);
    CHECK(req(c, q), "semi estratti");
    CHECK(!req(c, "EXTRACT pino") && strstr(cn_last_error(c), "semi"), "il pino non da' semi");
    get_inventory(c);
    char key[40];
    snprintf(key, sizeof key, "fruit_%s", ripe);
    CHECK(cn_inv_qty(c, key) == fruits - 1, "il frutto e' consumato");
    snprintf(key, sizeof key, "seed_%s", ripe);
    CHECK(cn_inv_qty(c, key) == seeds0 + plant_find(ripe)->seed_yield, "resa dell'estrattore");
out:
    cn_close(c);
    stop(srv, th);
    db_close(db);
    printf(fails ? "agricoltura: %d FALLITI\n" : "agricoltura: OK\n", fails);
    return fails != 0;
}
