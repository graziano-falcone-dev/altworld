/* test_compose.c - gemme rare da gemme non comuni di grossa taglia, gemme composte con livello del gioielliere,
 * rosa con nome del primo creatore (filtro anti-offese, nome unico), incastonatura della composta.
 * uso: test_compose <socket-mariadb> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../rules/rules.h"
#include "../rules/life.h"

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

static const char *ROSE_A = "diamond,diamond,diamond,diamond,diamond,emerald,emerald,emerald,emerald,emerald,"
                            "star_ruby,star_ruby,star_ruby,star_ruby,star_ruby";
static const char *ROSE_B = "star_ruby,emerald,diamond,star_ruby,emerald,diamond,star_ruby,emerald,diamond,"
                            "star_ruby,emerald,diamond,star_ruby,emerald,diamond";           /* stessa, altro ordine */

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256], b[320];

    /* regole */
    const char *g3[] = { "star_ruby", "diamond", "emerald" }, *bad[] = { "diamond", "ruby" };
    CHECK(composite_config(g3, 3, b, sizeof b) == 3 && !strcmp(b, "diamond,emerald,star_ruby"), "configurazione ordinata");
    CHECK(composite_config(bad, 2, b, sizeof b) == -1, "il rubino non e' raro");
    CHECK(composite_for(15) && composite_for(15)->jeweler_level == 250 && !composite_for(7), "composte per numero di pietre");
    CHECK(!strcmp(rare_gem_source("star_ruby"), "ruby") && !rare_gem_source("ruby"), "sorgenti delle rare");
    CHECK(name_offensive("C4zz0ne") && name_offensive("f_u_c_k") && name_offensive("Merrrda") && name_offensive("STRONZO"),
          "nomi offensivi riconosciuti");
    CHECK(!name_offensive("Aurora") && !name_offensive("Stella_del_mattino") && !name_offensive("Rosa_dei_venti"),
          "nomi puliti ammessi");
    int big = 0;
    for (unsigned r = 0; r < 200000 && !big; r += 13) { mining_yield y = mining_roll(r); big = y.gem && !strncmp(y.gem, "rawgem_big_", 11); }
    CHECK(big, "lo scavo trova a volte gemme di grossa taglia");

    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_compose") == 0 && db_exec(db, "CREATE DATABASE altworld_t_compose") == 0 &&
          db_exec(db, "USE altworld_t_compose") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");
    /* banco in (11,12): alice a sinistra, bob sotto */
    db_character a = { 0, "alice", 10, 12, 0, 0, 0, 0 }, bo = { 0, "bob", 11, 13, 0, 0, 0, 0 };
    CHECK(db_character_save(db, &a) == 0 && db_character_save(db, &bo) == 0, "personaggi");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.hand_slots = 60;              /* la capienza della borsa si prova in test_items */
    sc.stamina_attack = sc.stamina_heavy = 0;   /* la stamina non limita le prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_compose");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);
    cnet *al = all[0] = cn_connect("127.0.0.1", port, "alice", err, sizeof err);
    cnet *bob = all[1] = cn_connect("127.0.0.1", port, "bob", err, sizeof err);
    CHECK(al && bob, "due giocatori");
    if (!al || !bob) goto out;
    pump(200);

    /* gemme rare: solo da una non comune di grossa taglia */
    db_inv_add(db, a.id, "rawgem_fine_quartz", 1);
    CHECK(!req(al, "CUTGEM diamond") && strstr(cn_last_error(al), "grezza"), "il quarzo pregiato normale non basta");
    db_inv_add(db, a.id, "rawgem_big_fine_quartz", 1);
    CHECK(req(al, "CUTGEM diamond") && db_inv_get(db, a.id, "gem_diamond") == 1 &&
          db_inv_get(db, a.id, "rawgem_big_fine_quartz") == 0, "diamante tagliato");

    /* composte */
    CHECK(!req(al, "COMPOSE diamond,diamond") && strstr(cn_last_error(al), "2 pietre"), "nessuna composta da 2");
    CHECK(!req(al, "COMPOSE diamond,ruby,beryl") && strstr(cn_last_error(al), "rare"), "solo gemme rare");
    CHECK(!req(al, "COMPOSE diamond,emerald,star_ruby") && strstr(cn_last_error(al), "livello 50"), "gioielliere 50");
    db_skill_save(db, a.id, "jeweler", 250, 0);
    db_skill_save(db, bo.id, "jeweler", 250, 0);
    CHECK(!req(al, "COMPOSE diamond,emerald,star_ruby") && strstr(cn_last_error(al), "insufficienti"), "gemme mancanti");
    db_inv_add(db, a.id, "gem_emerald", 1);
    db_inv_add(db, a.id, "gem_star_ruby", 1);
    CHECK(req(al, "COMPOSE star_ruby,diamond,emerald nome_ignorato"), "composta a tre");
    int tri = 0, n = 0;
    char nm[32] = "";
    CHECK(sscanf(cn_last_ok_text(al), "COMPOSE %d %d %31s", &tri, &n, nm) == 3 && n == 3 && !strcmp(nm, "-"),
          "le composte non rose non hanno nome");
    snprintf(b, sizeof b, "gem_c%d", tri);
    CHECK(db_inv_get(db, a.id, b) == 1 && db_inv_get(db, a.id, "gem_diamond") == 0, "gemme consumate, composta in inventario");

    /* rosa: il primo creatore sceglie il nome */
    db_inv_add(db, a.id, "gem_diamond", 10);
    db_inv_add(db, a.id, "gem_emerald", 10);
    db_inv_add(db, a.id, "gem_star_ruby", 10);
    snprintf(b, sizeof b, "COMPOSE %s", ROSE_A);
    CHECK(!req(al, b) && strstr(cn_last_error(al), "nome"), "rosa inedita: serve un nome");
    snprintf(b, sizeof b, "COMPOSE %s Merdaccia", ROSE_A);
    CHECK(!req(al, b) && strstr(cn_last_error(al), "non ammesso"), "filtro anti-offese");
    snprintf(b, sizeof b, "COMPOSE %s Aurora", ROSE_A);
    CHECK(req(al, b), "rosa Aurora");
    int rose = 0;
    CHECK(sscanf(cn_last_ok_text(al), "COMPOSE %d %d %31s", &rose, &n, nm) == 3 && n == 15 && !strcmp(nm, "Aurora"), "nome registrato");

    /* bob crea la stessa configurazione in altro ordine: riceve Aurora */
    db_inv_add(db, bo.id, "gem_diamond", 10);
    db_inv_add(db, bo.id, "gem_emerald", 10);
    db_inv_add(db, bo.id, "gem_star_ruby", 10);
    snprintf(b, sizeof b, "COMPOSE %s Tramonto", ROSE_B);
    CHECK(req(bob, b), "bob compone la stessa rosa");
    int rose2 = 0;
    CHECK(sscanf(cn_last_ok_text(bob), "COMPOSE %d %d %31s", &rose2, &n, nm) == 3 && rose2 == rose && !strcmp(nm, "Aurora"),
          "stessa configurazione, stesso nome");
    /* un'altra configurazione non puo' riusare il nome */
    db_inv_add(db, bo.id, "gem_diamond", 10);
    snprintf(b, sizeof b, "COMPOSE diamond,diamond,diamond,diamond,diamond,diamond,diamond,diamond,diamond,diamond,"
                          "emerald,emerald,emerald,emerald,emerald Aurora");
    CHECK(!req(bob, b) && strstr(cn_last_error(bob), "gia' usato"), "nome gia' usato da un'altra rosa");

    /* incastonatura in una spada di acciaio bianco (1 slot) */
    int sword = db_item_create(db, a.id, "sword", "white_steel", 1);
    snprintf(b, sizeof b, "SOCKET %d c%d", sword, rose);
    CHECK(req(al, b), "rosa incastonata");
    snprintf(b, sizeof b, "SOCKET %d c999", sword);
    CHECK(!req(al, b) && strstr(cn_last_error(al), "sconosciuta"), "composta inesistente");
    cn_request_inventory(al);
    for (int t = 0; t < 2000 && !cn_inventory_ready(al); t += 10) pump(10);
    const cn_cgem *cg = cn_cgem_by_id(al, rose);
    CHECK(cg && cg->gems == 15 && !strcmp(cg->name, "Aurora") && cg->points == 20, "il client vede la rosa (15 + 5)");
    cg = cn_cgem_by_id(al, tri);
    CHECK(cg && cg->gems == 3 && !cg->name[0] && cg->points == 4, "e la composta a tre (3 + 1)");
    int socketed = 0;
    for (int i = 0; i < cn_item_count(al); i++) {
        const cn_item *it = cn_item_at(al, i);
        snprintf(b, sizeof b, "c%d", rose);
        if (it->id == sword && it->ngems == 1 && !strcmp(it->gem[0], b)) socketed = 1;
    }
    CHECK(socketed, "la spada mostra la rosa nello slot");

    /* ordini del pannello inventario: gemelli, incastonature, composte */
    int s2 = db_item_create(db, a.id, "sword", "white_steel", 2), s3 = db_item_create(db, a.id, "sword", "white_steel", 2);
    db_inv_add(db, a.id, "gem_diamond", 3);
    cn_request_inventory(al);
    for (int t = 0; t < 2000 && !cn_inventory_ready(al); t += 10) pump(10);
    cn_menu_act acts[24];
    int fuse = 0, sock = 0, comp3 = 0, rose_txt = 0, eq = 0, full = 1;
    for (int e = 0; e < cn_inv_count(al) + cn_item_count(al); e++) {
        int na = cn_item_actions(al, e, 0, acts, 24);
        int is_item = e >= cn_inv_count(al);
        const cn_item *it = is_item ? cn_item_at(al, e - cn_inv_count(al)) : NULL;
        for (int i = 0; i < na; i++) {
            if (it && it->id == s2) {
                snprintf(b, sizeof b, "FUSE %d %d", s2, s3); fuse |= !strcmp(acts[i].cmd, b);
                snprintf(b, sizeof b, "SOCKET %d diamond", s2); sock |= !strcmp(acts[i].cmd, b);
                snprintf(b, sizeof b, "EQUIP %d", s2); eq |= !strcmp(acts[i].cmd, b);
            }
            if (it && it->id == sword && !strncmp(acts[i].cmd, "SOCKET", 6)) full = 0;   /* 1 slot gia' pieno */
            if (!is_item && !strcmp(cn_inv_at(al, e, NULL), "gem_diamond")) {
                comp3 |= !strncmp(acts[i].cmd, "COMPOSE ", 8) && !acts[i].needs_text && strstr(acts[i].label, "a tre");
                rose_txt |= strstr(acts[i].label, "rosa") && acts[i].needs_text;
            }
        }
    }
    CHECK(fuse && sock && eq && full, "oggetto: indossa, fondi con il gemello, incastona solo con slot liberi");
    CHECK(comp3 && rose_txt, "gemma rara: composte possibili, la rosa chiede il nome");
out:
    for (int i = 0; i < 2; i++) cn_close(all[i]);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "gemme composte: %d FALLITI\n" : "gemme composte: OK\n", fails);
    return fails != 0;
}
