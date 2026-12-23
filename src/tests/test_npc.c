/* test_npc.c - NPG nel server: assoldare, comprare, costruire il golem, cura e fedelta' per differenza di tempo
 * (anche offline), seguito del proprietario, congedo. uso: test_npc <socket-mariadb-di-prova> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static void pump2(cnet *a, cnet *b, int ms) { for (int t = 0; t < ms; t += 10) { if (a) cn_pump(a, 5); if (b) cn_pump(b, 5); } }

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

static const cn_actor *actor_named(cnet *c, const char *name);

/* Attende che un giocatore sparisca: il server lo toglie dopo aver salvato i suoi NPG. */
static void wait_gone(cnet *c, const char *name)
{
    for (int t = 0; t < 5000 && actor_named(c, name); t += 10) cn_pump(c, 10);
    pump2(NULL, c, 100);
}

static int hire(cnet *c, const char *type, const char *name)
{
    char b[80];
    snprintf(b, sizeof b, "HIRE %s %s", type, name);
    if (!req(c, b)) return 0;
    int id = 0;
    sscanf(cn_last_ok_text(c), "HIRE %d", &id);
    return id;
}

static const cn_npc *npc_named(cnet *c, const char *name)
{
    cn_request_npcs(c);
    for (int t = 0; t < 2000 && !cn_npcs_ready(c); t += 10) cn_pump(c, 10);
    for (int i = 0; i < cn_npc_count(c); i++) if (!strcmp(cn_npc_at(c, i)->name, name)) return cn_npc_at(c, i);
    return NULL;
}

static const cn_actor *actor_named(cnet *c, const char *name)
{
    for (int i = 1; i < 4096; i++) {
        const cn_actor *a = cn_actor_by_id(c, i);
        if (a && !strcmp(a->name, name)) return a;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256], b[80];
    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_npc") == 0 && db_exec(db, "CREATE DATABASE altworld_t_npc") == 0 &&
          db_exec(db, "USE altworld_t_npc") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* taverna e schiavista accanto al punto di nascita (10,12); il banco e' gia' a (11,12) */
    CHECK(db_exec(db, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES "
                      "('taverna', 3, 1, 9, 12), ('schiavista', 3, 1, 10, 13)") == 0, "venditori");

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
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_npc");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);

    cnet *alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    cnet *bob = NULL;
    CHECK(alice != NULL, "alice");
    if (!alice) goto out;
    pump2(alice, NULL, 100);
    db_character ch;
    CHECK(db_character_load(db, "alice", &ch) == 1, "personaggio");

    CHECK(!hire(alice, "dragon", "x") && strstr(cn_last_error(alice), "tipo"), "tipo sconosciuto");
    CHECK(!hire(alice, "mercenary", "bad-name") && strstr(cn_last_error(alice), "nome"), "nome non valido");
    int brutus = hire(alice, "mercenary", "brutus");
    CHECK(brutus > 0, "mercenario assoldato alla taverna");
    CHECK(!hire(alice, "golem", "gollum") && strstr(cn_last_error(alice), "nucleo"), "golem: serve il nucleo");
    db_inv_add(db, ch.id, "golem_core", 1);
    int gollum = hire(alice, "golem", "gollum");
    CHECK(gollum > 0, "golem costruito al banco");
    int spartaco = hire(alice, "slave", "spartaco");
    CHECK(spartaco > 0, "schiavo comprato");
    int extra = hire(alice, "mercenary", "extra");
    CHECK(extra > 0 && !hire(alice, "mercenary", "troppo") && strstr(cn_last_error(alice), "troppi"), "limite di NPG");
    snprintf(b, sizeof b, "DISMISS %d", extra);
    CHECK(req(alice, b), "congedo");
    pump2(alice, NULL, 100);
    CHECK(actor_named(alice, "npc_brutus") && actor_named(alice, "npc_gollum") && !actor_named(alice, "npc_extra"),
          "NPG visibili in mappa, il congedato no");

    const cn_npc *n = npc_named(alice, "gollum");
    CHECK(n && n->loyalty == 100.0 && n->companion == 1 && !strcmp(n->type, "golem"), "golem: fedelta' 100% fissa");
    n = npc_named(alice, "brutus");
    CHECK(n && n->loyalty < 0.01 && n->companion == 0 && n->care == 0, "mercenario: fedelta' iniziale 0");
    snprintf(b, sizeof b, "CARE %d 9", brutus);
    CHECK(!req(alice, b), "cura non valida");
    snprintf(b, sizeof b, "CARE %d 4", brutus);
    CHECK(req(alice, b), "carne e arrosto");
    snprintf(b, sizeof b, "CARE %d 3", gollum);
    CHECK(req(alice, b), "anche il golem accetta l'impostazione");

    /* seguito: solo brutus segue, gli altri restano */
    snprintf(b, sizeof b, "FOLLOW %d 0", gollum);
    CHECK(req(alice, b), "il golem resta");
    snprintf(b, sizeof b, "FOLLOW %d 0", spartaco);
    CHECK(req(alice, b), "lo schiavo resta");
    cn_move(alice, LG_DIR_UP); pump2(alice, NULL, 120);
    for (int i = 0; i < 3; i++) { cn_move(alice, LG_DIR_LEFT); pump2(alice, NULL, 120); }
    pump2(alice, NULL, 500);
    const cn_actor *me = cn_actor_by_id(alice, cn_self(alice)), *br = actor_named(alice, "npc_brutus");
    CHECK(me && me->gx == 7 && me->gy == 11, "alice si e' spostata (gli NPG non la bloccano)");
    CHECK(me && br && abs(me->gx - br->gx) + abs(me->gy - br->gy) <= 1, "brutus segue alice");
    const cn_actor *sp = actor_named(alice, "npc_spartaco");
    CHECK(sp && abs(10 - sp->gx) + abs(12 - sp->gy) <= 1, "spartaco e' rimasto");

    /* bob entra e vede gli NPG di alice */
    bob = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    pump2(alice, bob, 200);
    CHECK(bob && actor_named(bob, "npc_brutus") && actor_named(bob, "npc_spartaco"), "bob vede gli NPG");

    /* uscita: gli NPG spariscono con il proprietario; 47 giorni offline con carne e arrosto: compagno */
    cn_close(alice);
    alice = NULL;
    wait_gone(bob, "alice");
    CHECK(!actor_named(bob, "npc_brutus"), "gli NPG escono con il proprietario");
    db_exec(db, "UPDATE npcs SET care_since = care_since - 47*86400");
    alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    CHECK(alice != NULL, "alice rientra");
    if (!alice) goto out;
    pump2(alice, bob, 200);
    n = npc_named(alice, "brutus");
    CHECK(n && n->loyalty == 100.0 && n->companion == 1, "47 giorni a 2,14%: compagno definitivo");
    n = npc_named(alice, "spartaco");
    CHECK(n && n->loyalty < 0.01 && n->companion == 0, "pane e acqua: nessuna crescita");
    CHECK(actor_named(bob, "npc_brutus") && actor_named(alice, "npc_gollum"), "NPG di nuovo in mappa");

    /* esperienza: lo schiavo in miniera, il mercenario a caccia, il golem non cresce; 10 ore offline */
    n = npc_named(alice, "spartaco");
    CHECK(n && n->hp == 30 && n->resistance == 20 && n->agility == 10 && !strcmp(n->task, "none"), "valori di partenza");
    snprintf(b, sizeof b, "TASK %d pesca", spartaco);
    CHECK(!req(alice, b) && strstr(cn_last_error(alice), "compito"), "compito sconosciuto");
    snprintf(b, sizeof b, "TASK %d mine", spartaco);
    CHECK(req(alice, b), "spartaco in miniera");
    snprintf(b, sizeof b, "TASK %d hunt", brutus);
    CHECK(req(alice, b), "brutus a caccia");
    snprintf(b, sizeof b, "TASK %d mine", gollum);
    CHECK(req(alice, b), "anche il golem lavora");
    n = npc_named(alice, "brutus");
    CHECK(n && n->follow == 0 && !strcmp(n->task, "hunt"), "chi ha un compito non segue");
    cn_close(alice);
    alice = NULL;
    wait_gone(bob, "alice");
    db_exec(db, "UPDATE npcs SET task_since = task_since - 10*3600");
    alice = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    CHECK(alice != NULL, "alice rientra di nuovo");
    if (!alice) goto out;
    pump2(alice, bob, 200);
    n = npc_named(alice, "spartaco");
#define NEAR(a, b) ((a) > (b) - 0.05 && (a) < (b) + 0.05)
    CHECK(n && NEAR(n->hp, 35) && NEAR(n->resistance, 23) && NEAR(n->agility, 10), "miniera: HP e resistenza");
    n = npc_named(alice, "brutus");
    CHECK(n && NEAR(n->hp, 33) && NEAR(n->resistance, 22) && NEAR(n->agility, 14), "caccia: agilita', HP e resistenza");
    n = npc_named(alice, "gollum");
    CHECK(n && n->hp == 30 && n->resistance == 20, "il golem non evolve");
    snprintf(b, sizeof b, "TASK %d none", brutus);
    CHECK(req(alice, b), "brutus richiamato");
    n = npc_named(alice, "brutus");
    CHECK(n && n->follow == 1 && !strcmp(n->task, "none"), "richiamato, torna a seguire");
    {
        char cmd[12][40], lab[12][32], want[40];
        int na = n ? cn_npc_actions(n, cmd, lab, 12) : 0, ok = 0;
        for (int i = 0; i < na; i++) {
            snprintf(want, sizeof want, "FOLLOW %d 0", brutus); ok += !strcmp(cmd[i], want);
            snprintf(want, sizeof want, "TASK %d hunt", brutus); ok += !strcmp(cmd[i], want);
            snprintf(want, sizeof want, "CARE %d 4", brutus);    ok += !strcmp(cmd[i], want);
            snprintf(want, sizeof want, "DISMISS %d", brutus);   ok += !strcmp(cmd[i], want);
            snprintf(want, sizeof want, "TASK %d none", brutus); ok -= !strcmp(cmd[i], want) * 10;
        }
        CHECK(na == 9 && ok == 4, "ordini del menu compagni (senza 'richiama' se non ha compiti)");
    }
out:
    cn_close(alice);
    cn_close(bob);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "npg: %d FALLITI\n" : "npg: OK\n", fails);
    return fails != 0;
}
