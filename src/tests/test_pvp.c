/* test_pvp.c - PvP sempre attivo tranne nelle zone consacrate; colpire un inabile allunga la sua inabilita' e
 * marchia chi colpisce (cumulativo); il marchiato non commercia con gli NPG; soccorso con la benda (RESCUE).
 * uso: test_pvp <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static cnet *all[4];
static void pump(int ms) { for (int t = 0; t < ms; t += 10) for (int i = 0; i < 4; i++) if (all[i]) cn_pump(all[i], 2); }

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
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_pvp") == 0 && db_exec(db, "CREATE DATABASE altworld_t_pvp") == 0 &&
          db_exec(db, "USE altworld_t_pvp") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* alice e bob fuori; carol e dave dentro il tempio (20..22, 20..22); taverna accanto ad alice */
    db_character a = { 0, "alice", 14, 12, 0, 0, 0, 0 }, b = { 0, "bob", 15, 12, 0, 0, 0, 0 },
                 c = { 0, "carol", 20, 20, 0, 0, 0, 0 }, d = { 0, "dave", 21, 20, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &b) == 0 && db_character_save(db, &c) == 0 &&
          db_character_save(db, &d) == 0, "personaggi");
    CHECK(db_exec(db, "INSERT INTO safe_zones (x1, y1, x2, y2, name) VALUES (20, 20, 22, 22, 'tempio')") == 0 &&
          db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('taverna', 3, 1, 14, 11)") == 0 &&
          db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('mercante', 3, 1, 20, 21)") == 0,
          "tempio, taverna e mercante");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.attack_ticks = 1;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_pvp");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    const char *names[4] = { "alice", "bob", "carol", "dave" };
    for (int i = 0; i < 4; i++) all[i] = cn_connect("127.0.0.1", port, names[i], err, sizeof err);
    cnet *al = all[0], *bo = all[1], *ca = all[2], *da = all[3];
    CHECK(al && bo && ca && da, "quattro giocatori");
    if (!al || !bo || !ca || !da) goto out;
    pump(300);

    /* valuta: il mercante vende per monete */
    db_character cc, ac0;
    db_character_load(db, "carol", &cc);
    db_character_load(db, "alice", &ac0);
    CHECK(!req(ca, "BUY bandage") && strstr(cn_last_error(ca), "monete"), "senza monete niente acquisti");
    db_inv_add(db, cc.id, "coin", 100);
    CHECK(req(ca, "BUY bandage 2") && db_inv_get(db, cc.id, "coin") == 90 && db_inv_get(db, cc.id, "bandage") == 2, "bende comprate");
    CHECK(!req(ca, "BUY sword") && strstr(cn_last_error(ca), "vendita"), "merce non in vendita");
    CHECK(!req(al, "BUY bandage") && strstr(cn_last_error(al), "mercante"), "lontano dal mercante");
    /* mercenari a pagamento */
    CHECK(!req(al, "HIRE mercenary brutto") && strstr(cn_last_error(al), "50 monete"), "il mercenario costa 50 monete");
    db_inv_add(db, ac0.id, "coin", 60);
    CHECK(req(al, "HIRE mercenary brutto") && db_inv_get(db, ac0.id, "coin") == 10, "mercenario pagato");
    int mid = 0;
    sscanf(cn_last_ok_text(al), "HIRE %d", &mid);
    char dm[32];
    snprintf(dm, sizeof dm, "DISMISS %d", mid);
    cn_send(al, dm);
    pump(200);

    /* zona consacrata: niente combattimento */
    CHECK(cn_in_safe_zone(ca, 20, 20) && !cn_in_safe_zone(al, 14, 12), "il client conosce il tempio");
    double hp, mx;
    cn_clear_reply(ca);
    cn_action(ca, LG_DIR_RIGHT);
    pump(200);
    CHECK(strstr(cn_last_error(ca), "consacrata"), "nel tempio non si combatte");
    CHECK(cn_hp(da, &hp, &mx) == 0 && hp == mx, "dave illeso");

    /* fuori: alice colpisce bob fino a renderlo inabile */
    double hp0;
    cn_hp(bo, &hp0, &mx);
    cn_action(al, LG_DIR_RIGHT);
    pump(200);
    CHECK(cn_event_seen(bo, "PVPHITBY:alice") && cn_hp(bo, &hp, &mx) == 0 && hp < hp0, "PvP fuori dalle zone consacrate");
    for (int i = 0; i < 40 && !cn_incapacitated(bo); i++) { cn_action(al, LG_DIR_RIGHT); pump(60); }
    CHECK(cn_incapacitated(bo), "bob inabile");
    {   /* la richiesta di soccorso arriva agli altri */
        char nb[80];
        int seen = 0;
        pump(150);
        while (cn_notice_pop(ca, nb, sizeof nb)) if (strstr(nb, "bob chiede soccorso")) seen = 1;
        CHECK(seen, "richiesta di soccorso vista dagli altri");
    }
    CHECK(cn_mark_seconds(al) == 0, "sconfiggere non marchia");
    db_character bc;
    db_character_load(db, "bob", &bc);
    double days0 = bc.incap_days;

    /* infierire: l'azione su un inabile lo colpisce ancora; giorni aggiunti e marchio cumulativo */
    cn_action(al, LG_DIR_RIGHT);
    pump(200);
    long m1 = cn_mark_seconds(al);
    db_character_load(db, "bob", &bc);
    CHECK(bc.incap_days > days0 && cn_event_seen(bo, "TORMENT:alice"), "l'inabilita' di bob si allunga");
    CHECK(m1 > 0 && m1 <= (long)((bc.incap_days - days0) * 86400) + 2, "alice marchiata per i giorni inflitti");
    cn_action(al, LG_DIR_RIGHT);
    pump(200);
    CHECK(cn_mark_seconds(al) > m1, "il marchio e' cumulativo");
    for (int i = 0; i < 200; i++) { cn_action(al, LG_DIR_RIGHT); pump(30); }
    db_character_load(db, "bob", &bc);
    CHECK(bc.incap_days <= 5.0 + 1e-9, "tetto di 5 giorni");

    /* il marchiato non commercia con gli NPG */
    CHECK(!req(al, "HIRE mercenary brutto") && strstr(cn_last_error(al), "marchiato"), "niente mercenari al marchiato");

    /* soccorso con la benda (dall'inventario): l'azione non soccorre */
    db_character ac;
    db_character_load(db, "alice", &ac);
    CHECK(!req(al, "RESCUE 2") && strstr(cn_last_error(al), "benda"), "senza benda niente soccorso");
    db_inv_add(db, ac.id, "bandage", 1);
    cn_send(al, "RESCUE 2");
    pump(300);
    CHECK(!cn_incapacitated(bo), "bob soccorso");
    CHECK(!req(al, "RESCUE 0") && strstr(cn_last_error(al), "nessun inabile"), "nessuno da soccorrere");

    /* pietra del soccorso: l'inabile torna al villaggio; il marchiato non puo' usarla */
    for (int i = 0; i < 40 && !cn_incapacitated(bo); i++) { cn_action(al, LG_DIR_RIGHT); pump(60); }
    CHECK(cn_incapacitated(bo), "bob di nuovo inabile");
    db_character_load(db, "bob", &bc);
    CHECK(!req(bo, "USE rescue_stone") && strstr(cn_last_error(bo), "non ne hai"), "senza pietra");
    db_inv_add(db, bc.id, "rescue_stone", 1);
    cn_send(bo, "USE rescue_stone");
    pump(300);
    db_character_load(db, "bob", &bc);
    CHECK(!cn_incapacitated(bo) && bc.gx == 10 && bc.gy == 12 && db_inv_get(db, bc.id, "rescue_stone") == 0,
          "la pietra riporta bob al villaggio");
    db_inv_add(db, ac.id, "rescue_stone", 1);
    CHECK(!req(al, "USE rescue_stone") && strstr(cn_last_error(al), "marchiato"), "il marchiato non usa la pietra");

    /* il marchio sopravvive all'uscita */
    cn_close(al);
    all[0] = NULL;
    pump(300);
    al = all[0] = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    pump(300);
    CHECK(al && cn_mark_seconds(al) > 0, "marchio ricaricato al rientro");
out:
    for (int i = 0; i < 4; i++) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "pvp: %d FALLITI\n" : "pvp: OK\n", fails);
    return fails != 0;
}
