/* test_equip.c - equipaggiamento: uno per slot, scudo solo con la spada, peso entro il carico (30 + forza),
 * paperdoll visibile agli altri (GEAR), arma che cambia l'abilita' usata. uso: test_equip <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../rules/rules.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static cnet *all[2];
static void pump(int ms) { for (int t = 0; t < ms; t += 10) for (int i = 0; i < 2; i++) if (all[i]) cn_pump(all[i], 5); }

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

static int equip(cnet *c, int id, int on)
{
    char b[48];
    snprintf(b, sizeof b, "%s %d", on ? "EQUIP" : "UNEQUIP", id);
    return req(c, b);
}

static void get_inventory(cnet *c)
{
    cn_request_inventory(c);
    for (int t = 0; t < 2000 && !cn_inventory_ready(c); t += 10) pump(10);
}

static int equipped(cnet *c, int id)
{
    get_inventory(c);
    for (int i = 0; i < cn_item_count(c); i++) if (cn_item_at(c, i)->id == id) return cn_item_at(c, i)->equipped;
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
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_equip") == 0 && db_exec(db, "CREATE DATABASE altworld_t_equip") == 0 &&
          db_exec(db, "USE altworld_t_equip") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_equip");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    cnet *c = all[0] = cn_connect("127.0.0.1", port, "cavaliere", err, sizeof err);
    cnet *o = all[1] = cn_connect("127.0.0.1", port, "osservatore", err, sizeof err);
    CHECK(c && o, "due giocatori");
    if (!c || !o) goto out;
    pump(200);
    db_character ch;
    CHECK(db_character_load(db, "cavaliere", &ch) == 1, "personaggio");
    /* forza 10: carico 40. Oggetti creati direttamente nel database */
    int sword = db_item_create(db, ch.id, "sword", "steel", 2);
    int shield = db_item_create(db, ch.id, "shield", "steel", 1);
    int helm = db_item_create(db, ch.id, "helm", "steel", 1);
    int helm2 = db_item_create(db, ch.id, "helm", "leather", 1);
    int chest = db_item_create(db, ch.id, "chest", "steel", 1);
    int pants = db_item_create(db, ch.id, "pants", "steel", 1);
    int boots = db_item_create(db, ch.id, "boots", "steel", 1);
    int gloves = db_item_create(db, ch.id, "gloves", "steel", 1);
    int bag = db_item_create(db, ch.id, "bag", "leather", 1);
    CHECK(sword > 0 && bag > 0, "oggetti");

    CHECK(!equip(c, 99999, 1) && strstr(cn_last_error(c), "non trovati"), "oggetto inesistente");
    CHECK(equip(c, bag, 1) && equip(c, bag, 0), "la borsa si indossa e si toglie");
    CHECK(!equip(c, shield, 1) && strstr(cn_last_error(c), "spada"), "scudo senza spada");
    CHECK(equip(c, sword, 1) && strstr(cn_last_ok_text(c), "weapon"), "spada impugnata");
    CHECK(equip(c, shield, 1), "scudo con la spada");
    CHECK(!equip(c, sword, 1) && strstr(cn_last_error(c), "gia'"), "gia' indossato");
    double w, cap, bonus;
    pump(100);
    CHECK(cn_load(c, &w, &cap, &bonus) == 0 && w == 10 && cap == 40, "peso 4 + 6, carico 30 + forza");

    /* uno per slot: il secondo elmo sostituisce il primo */
    CHECK(equip(c, helm, 1) && equip(c, helm2, 1), "due elmi in sequenza");
    CHECK(equipped(c, helm) == 0 && equipped(c, helm2) == 1, "resta solo l'ultimo elmo");
    CHECK(equip(c, helm, 1), "elmo di metallo");                        /* 10 + 8 = 18 */
    CHECK(equip(c, chest, 1) && equip(c, pants, 1) && equip(c, boots, 1), "corazza, pantaloni, stivali");  /* 18+10+6+6 = 40 */
    pump(100);
    CHECK(cn_load(c, &w, &cap, &bonus) == 0 && w == 40 && bonus == 0, "al limite del carico, nessun bonus");
    CHECK(!equip(c, gloves, 1) && strstr(cn_last_error(c), "pesante"), "oltre il carico");
    cn_close(c);                                                         /* all'uscita il server salva le stat */
    all[0] = NULL;
    pump(300);
    db_exec(db, "UPDATE character_stats SET strength = 60");             /* +50 forza: rientro con 90 di carico */
    c = all[0] = cn_connect("127.0.0.1", port, "cavaliere", err, sizeof err);
    CHECK(c != NULL, "rientro");
    if (!c) goto out;
    pump(200);
    CHECK(equip(c, gloves, 1), "con piu' forza i guanti entrano");      /* 46 di peso, 60 di forza: 14 in piu' */
    pump(100);
    CHECK(cn_load(c, &w, &cap, &bonus) == 0 && w == 46 && cap == 90 && bonus > 0.59 && bonus < 0.61,
          "forza in eccesso: +0,2% ogni 4 punti");

    /* gli altri vedono il paperdoll */
    const cn_actor *a = cn_actor_by_id(o, cn_self(c));
    CHECK(a && (a->gear & (1 << EQ_HELM)) && (a->gear & (1 << EQ_WEAPON)) && (a->gear & (1 << EQ_SHIELD)),
          "l'osservatore vede elmo, arma e scudo");

    /* senza spada lo scudo si toglie */
    CHECK(equip(c, sword, 0), "spada riposta");
    CHECK(equipped(c, shield) == 0, "lo scudo segue la spada");
    pump(200);
    a = cn_actor_by_id(o, cn_self(c));
    CHECK(a && !(a->gear & (1 << EQ_WEAPON)) && !(a->gear & (1 << EQ_SHIELD)), "aggiornato per l'osservatore");

    /* gemme: percentuale sulle statistiche dell'oggetto (ambra +5% sull'attacco della spada) */
    int ws = db_item_create(db, ch.id, "sword", "white_steel", 1);
    CHECK(db_item_gem_add(db, ws, "amber") == 0, "ambra incastonata nella spada di acciaio bianco");
    double att0, def0, att, def;
    CHECK(cn_arms(c, &att0, &def0) == 0 && att0 == 0 && def0 > 0, "senza arma: niente attacco, difesa dall'armatura");
    CHECK(equip(c, ws, 1), "spada con l'ambra");
    pump(100);
    CHECK(cn_load(c, &w, &cap, &bonus) == 0 && cn_arms(c, &att, &def) == 0, "LOAD e ARMS");
    CHECK(att > 2 * item_stat_mult(5, bonus) - 0.01 && att < 2 * item_stat_mult(5, bonus) + 0.01,
          "attacco = 2 x livello x (1 + (5% ambra + forza in eccesso) / 100)");
    CHECK(att > 2.1, "l'ambra alza l'attacco");
out:
    for (int i = 0; i < 2; i++) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "equipaggiamento: %d FALLITI\n" : "equipaggiamento: OK\n", fails);
    return fails != 0;
}
