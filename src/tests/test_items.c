/* test_items.c - gemme e borsa nel server: lavorazione, incastonatura, slot per livello, pietre che seguono
 * la fusione, capacita' della borsa. uso: test_items <socket-mariadb-di-prova> */
#include <stdio.h>
#include <string.h>
#include "../server/server.h"
#include "../server/client_net.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }
static void pump(cnet *c, int ms) { for (int t = 0; t < ms; t += 10) cn_pump(c, 10); }

/* Invia una riga e attende OK o ERR. Ritorna 1 se OK. */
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

static int craft(cnet *c, const char *kind, const char *mat)
{
    char b[64];
    snprintf(b, sizeof b, "CRAFT %s %s", kind, mat);
    int id = 0;
    return req(c, b) && cn_last_ok(c, &id, NULL) ? id : 0;
}

static void inventory(cnet *c)
{
    cn_request_inventory(c);
    for (int t = 0; t < 2000 && !cn_inventory_ready(c); t += 10) cn_pump(c, 10);
}

static const cn_item *item_by_id(cnet *c, int id)
{
    for (int i = 0; i < cn_item_count(c); i++) if (cn_item_at(c, i)->id == id) return cn_item_at(c, i);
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
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_items") == 0 && db_exec(db, "CREATE DATABASE altworld_t_items") == 0 &&
          db_exec(db, "USE altworld_t_items") == 0 && db_exec_file(db, "data/database/schema.sql") == 0 &&
          db_exec_file(db, "data/database/seed_test.sql") == 0, "database pulito");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20; sc.hand_slots = 8;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_items");
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);

    cnet *c = cn_connect("127.0.0.1", server_port(srv), "gemma", err, sizeof err);
    CHECK(c != NULL, "connessione");
    if (!c) goto out;
    pump(c, 100);
    db_character ch;
    CHECK(db_character_load(db, "gemma", &ch) == 1, "personaggio nel database");
    /* nasce in (10,12), accanto al banco (11,12) */
    db_inv_add(db, ch.id, "ingot_copper", 30);
    db_inv_add(db, ch.id, "strips", 30);
    db_inv_add(db, ch.id, "leather", 18);
    db_inv_add(db, ch.id, "rawgem_quartz", 2);
    db_inv_add(db, ch.id, "rawgem_amber", 1);

    /* lavorazione delle gemme */
    CHECK(!req(c, "CUTGEM unobtainium") && strstr(cn_last_error(c), "sconosciuta"), "gemma sconosciuta");
    CHECK(!req(c, "CUTGEM ruby") && strstr(cn_last_error(c), "grezza"), "senza gemma grezza");
    CHECK(req(c, "CUTGEM quartz") && req(c, "CUTGEM quartz") && req(c, "CUTGEM amber"), "tre gemme lavorate");
    CHECK(!req(c, "CUTGEM quartz"), "le grezze sono finite");
    int lv; long pt;
    CHECK(cn_skill(c, "jeweler", &lv, &pt) == 0 && pt == 3, "abilita' del gioielliere");
    inventory(c);
    CHECK(cn_inv_qty(c, "gem_quartz") == 2 && cn_inv_qty(c, "gem_amber") == 1 && cn_inv_qty(c, "rawgem_quartz") == 0,
          "inventario delle gemme");

    /* capacita': 8 posti di tasche; occupano un posto ogni pila (lingotti, strisce, cuoio, due gemme = 5) e ogni
     * oggetto costruito non indossato; la borsa indossata aggiunge i suoi posti */
    int s1 = craft(c, "sword", "copper"), s2 = craft(c, "sword", "copper");
    CHECK(s1 && s2, "due spade");
    int bag1 = craft(c, "bag", "leather");
    CHECK(bag1, "borsa costruita (occupa un posto finche' non e' indossata)");
    CHECK(!craft(c, "sword", "copper") && strstr(cn_last_error(c), "borsa piena"), "terza spada: tasche piene");
    snprintf(b, sizeof b, "EQUIP %d", bag1);
    CHECK(req(c, b), "borsa indossata");
    int s3 = craft(c, "sword", "copper");
    CHECK(s3, "con la borsa c'e' posto");
    int bl, used, cap, stones; double red;
    inventory(c);
    CHECK(cn_bag(c, &bl, &used, &cap, &red, &stones) == 0 && bl == 1 && used == 8 && cap == 8 + 5 && stones == 0 &&
          cn_bags_worn(c) == 1, "riepilogo borsa livello 1");

    /* slot per gemme: rame livello 1 = 0, livello 2 = 1 */
    snprintf(b, sizeof b, "SOCKET %d quartz", s1);
    CHECK(!req(c, b) && strstr(cn_last_error(c), "slot"), "rame livello 1: nessuno slot");
    snprintf(b, sizeof b, "FUSE %d %d", s1, s2);
    CHECK(req(c, b), "fusione a livello 2");
    snprintf(b, sizeof b, "SOCKET %d quartz", s1);
    CHECK(req(c, b) && strstr(cn_last_ok_text(c), "SOCKET"), "quarzo incastonato");
    CHECK(!req(c, b) && strstr(cn_last_error(c), "slot"), "un solo slot al livello 2");
    snprintf(b, sizeof b, "SOCKET %d nothing", s1);
    CHECK(!req(c, b), "gemma inesistente");

    /* le pietre seguono la fusione: s3 (+ambra) con s4 a livello 2, poi s1 + s3 = livello 3 con due pietre */
    int s4 = craft(c, "sword", "copper");
    snprintf(b, sizeof b, "FUSE %d %d", s3, s4);
    CHECK(s4 && req(c, b), "seconda spada di livello 2");
    snprintf(b, sizeof b, "SOCKET %d amber", s3);
    CHECK(req(c, b), "ambra incastonata");
    snprintf(b, sizeof b, "FUSE %d %d", s1, s3);
    CHECK(req(c, b), "fusione a livello 3");
    inventory(c);
    const cn_item *it = item_by_id(c, s1);
    CHECK(it && it->level == 3 && it->ngems == 2, "le due pietre nell'oggetto fuso");
    CHECK(item_by_id(c, s3) == NULL, "il gemello e' consumato");

    /* borsa: fusione oltre il livello 5 permessa (max 20), pietre di stat solo dal livello 10 */
    int bag2 = craft(c, "bag", "leather");
    snprintf(b, sizeof b, "FUSE %d %d", bag1, bag2);
    CHECK(bag2 && req(c, b), "fusione delle borse");
    inventory(c);
    CHECK(cn_bag(c, &bl, &used, &cap, &red, &stones) == 0 && bl == 2 && cap == 8 + 7, "borsa livello 2: 7 slot");
    snprintf(b, sizeof b, "SOCKET %d quartz", bag1);
    CHECK(!req(c, b) && strstr(cn_last_error(c), "slot"), "borsa livello 2: nessuna pietra di stat");
    db_exec(db, "UPDATE items SET level=10 WHERE kind='bag'");
    CHECK(req(c, b), "borsa livello 10: una pietra di stat");
    inventory(c);
    CHECK(cn_bag(c, &bl, &used, &cap, &red, &stones) == 0 && bl == 10 && stones == 1 && red > 9.5 && red < 9.7 &&
          cap == 8 + 59, "riepilogo borsa livello 10");
    /* al massimo due borse indossate */
    int bag3 = craft(c, "bag", "leather"), bag4 = craft(c, "bag", "leather");
    snprintf(b, sizeof b, "EQUIP %d", bag3);
    CHECK(bag3 && bag4 && req(c, b), "seconda borsa indossata");
    snprintf(b, sizeof b, "EQUIP %d", bag4);
    CHECK(!req(c, b) && strstr(cn_last_error(c), "massimo"), "terza borsa rifiutata");

    /* lontano dal banco */
    cn_move(c, LG_DIR_LEFT);
    pump(c, 300);
    CHECK(!req(c, "CUTGEM amber") && strstr(cn_last_error(c), "banco"), "serve il banco per lavorare le gemme");
out:
    cn_close(c);
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "oggetti: %d FALLITI\n" : "oggetti: OK\n", fails);
    return fails != 0;
}
