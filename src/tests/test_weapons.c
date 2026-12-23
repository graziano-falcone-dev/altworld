/* test_weapons.c - armi da mischia: ascia, mazza, pugnale, lancia. Forgia, scudo, abilita' propria, portata della
 * lancia, cadenza e stamina secondo l'arma, tipo di arma visto dagli altri client.
 * uso: test_weapons <socket-mariadb> */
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

/* Un colpo di c verso destra: danno subito da o (0 se nessuno). */
static double strike(cnet *c, cnet *o)
{
    double h0 = 0, h1 = 0, m;
    cn_hp(o, &h0, &m);
    cn_action(c, LG_DIR_RIGHT);
    pump(400);
    cn_hp(o, &h1, &m);
    return h0 - h1;
}

static double sta(cnet *c) { double v = -1, m; cn_stamina(c, &v, &m); return v; }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_weapons") == 0 && db_exec(db, "CREATE DATABASE altworld_t_weapons") == 0 &&
          db_exec(db, "USE altworld_t_weapons") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* alice e bob a due riquadri di distanza, sulla stessa riga; il banco e' a (11,12) */
    db_character a = { 0, "alice", 10, 14, 0, 0, 0, 0 }, b = { 0, "bob", 12, 14, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &b) == 0, "personaggi");
    server_config sc;
    server_config_defaults(&sc);
    sc.combat_random = 0; sc.hp_regen_permille = 0;
    sc.hand_slots = 60; sc.stamina_attack = 10; sc.stamina_regen = 0;
    sc.port = 0; sc.tick_ms = 20;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_weapons");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    cnet *al = all[0] = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    cnet *bo = all[1] = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    CHECK(al && bo, "due giocatori");
    if (!al || !bo) goto out;
    pump(300);
    db_character ch;
    CHECK(db_character_load(db, "alice", &ch) == 1, "personaggio");
    int id[4], shield = db_item_create(db, ch.id, "shield", "steel", 1), sword = db_item_create(db, ch.id, "sword", "steel", 1);
    static const char *K[4] = { "axe", "mace", "dagger", "spear" };
    for (int i = 0; i < 4; i++) id[i] = db_item_create(db, ch.id, K[i], "steel", 1);
    CHECK(id[3] > 0 && shield > 0 && sword > 0, "oggetti");

    /* scudo: resta con pugnale e lancia, l'ascia lo fa riporre */
    CHECK(equip(al, sword, 1) && equip(al, shield, 1), "spada e scudo");
    CHECK(strike(al, bo) == 0 && sta(al) == 100, "la spada non arriva a due riquadri");
    CHECK(equip(al, id[2], 1) && equipped(al, shield) == 1 && equipped(al, sword) == 0, "pugnale: lo scudo resta");
    CHECK(equip(al, id[0], 1) && equipped(al, shield) == 0, "ascia: lo scudo si ripone");
    CHECK(!equip(al, shield, 1), "niente scudo con l'ascia");

    /* lancia: due riquadri, costo in stamina 110%, abilita' propria, tipo visto da bob */
    CHECK(equip(al, id[3], 1), "lancia impugnata");
    pump(200);
    const cn_actor *v = cn_actor_by_id(bo, cn_self(al));
    CHECK(v && v->weapon == IT_SPEAR + 1, "bob vede la lancia");
    double dl = strike(al, bo);
    CHECK(dl > 0, "la lancia colpisce a due riquadri");
    CHECK(sta(al) == 89, "stamina della lancia: 11");
    int lv; long pt;
    CHECK(cn_skill(al, "spear", &lv, &pt) == 0 && pt == 1, "abilita' della lancia");

    /* da vicino: il danno segue l'attacco dell'arma */
    cn_move(al, LG_DIR_RIGHT);
    pump(400);
    double d[4];
    for (int i = 0; i < 4; i++) { CHECK(equip(al, id[i], 1), "arma impugnata"); d[i] = strike(al, bo); }
    CHECK(d[1] > d[0] && d[0] > d[3] && d[3] > d[2] && d[2] > 0, "danno: mazza > ascia > lancia > pugnale");
    CHECK(sta(al) == 89 - 13 - 14 - 6 - 11, "stamina per arma");
    CHECK(equip(al, id[3], 0), "lancia riposta");
    pump(200);
    v = cn_actor_by_id(bo, cn_self(al));
    CHECK(v && v->weapon == 0, "bob vede le mani vuote");

    /* chi entra dopo riceve il tipo di arma */
    CHECK(equip(al, id[1], 1), "mazza");
    cn_close(bo);
    all[1] = NULL;
    pump(300);
    bo = all[1] = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    pump(300);
    v = bo ? cn_actor_by_id(bo, cn_self(al)) : NULL;
    CHECK(v && v->weapon == IT_MACE + 1, "chi rientra vede la mazza");

    /* forgia al banco */
    cn_move(al, LG_DIR_UP);
    pump(400);                                           /* (11,13), sotto il banco */
    db_inv_add(db, ch.id, "ingot_steel", 2); db_inv_add(db, ch.id, "strips", 2); db_inv_add(db, ch.id, "planks", 3);
    cn_clear_reply(al);
    cn_craft(al, "spear", "steel");
    for (int t = 0; t < 3000 && !cn_last_ok(al, NULL, NULL) && !cn_last_error(al)[0]; t += 20) pump(20);
    CHECK(cn_last_ok(al, NULL, NULL) && db_inv_get(db, ch.id, "planks") == 0 && db_inv_get(db, ch.id, "ingot_steel") == 0, "lancia forgiata");
out:
    for (int i = 0; i < 2; i++) if (all[i]) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "armi: %d FALLITI\n" : "armi: OK\n", fails);
    return fails != 0;
}
