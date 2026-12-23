/* test_auth.c - registrazione, accesso, blocco dei tentativi, chiave macchina, reset con codice via e-mail. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../common/auth.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void *run(void *p) { server_run(p); return NULL; }

static int count_outbox(const char *dir)
{
    int n = 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d))) if (strstr(e->d_name, ".eml")) n++;
    closedir(d);
    return n;
}

/* codice di 6 cifre dall'e-mail piu' recente per il destinatario; ritorna 0 se trovato.
 * I nomi sono "secondi-casuale": a parita' di secondo l'ordine non dice quale sia l'ultima,
 * per questo si filtra prima per destinatario. */
static int read_code(const char *dir, char *code, const char *to)
{
    DIR *d = opendir(dir);
    if (!d) return -1;
    struct dirent *e;
    char want[120], path[300];
    snprintf(want, sizeof want, "To: %s", to);
    char best[300] = "";
    int ok = -1;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".eml") || strcmp(e->d_name, best) <= 0) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        size_t sz;
        char *txt = (char *)plat_file_read(path, &sz);
        if (!txt) continue;
        const char *p = strstr(txt, want) ? strstr(txt, "e': ") : NULL;
        char c[16];
        if (p && sscanf(p + 4, "%7[0-9]", c) == 1 && strlen(c) == 6) {
            snprintf(best, sizeof best, "%s", e->d_name);
            strcpy(code, c);
            ok = 0;
        }
        plat_free(txt);
    }
    closedir(d);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char err[256];
    const char *outbox = "test/outbox";
#ifdef _WIN32
    system("if exist test\\outbox rmdir /s /q test\\outbox");
#else
    system("rm -rf test/outbox");
#endif

    db_config admin = { NULL, argv[1], "root", "", NULL, 0 };
    altdb *db = db_open(&admin, err, sizeof err);
    CHECK(db != NULL, "admin");
    if (!db) return 1;
    CHECK(db_exec(db, "DROP DATABASE IF EXISTS altworld_t_auth") == 0 && db_exec(db, "CREATE DATABASE altworld_t_auth") == 0 &&
          db_exec(db, "USE altworld_t_auth") == 0 && db_exec_file(db, "data/database/schema.sql") == 0, "database pulito");

    server_config sc;
    server_config_defaults(&sc);
    sc.hp_regen_permille = 0;        /* niente guarigione naturale: vita prevedibile nelle prove */
    sc.combat_random = 0;            /* colpi sempre a segno: esiti ripetibili */
    sc.port = 0; sc.tick_ms = 20;
    snprintf(sc.db_socket, sizeof sc.db_socket, "%s", argv[1]);
    snprintf(sc.db_user, sizeof sc.db_user, "root");
    snprintf(sc.db_name, sizeof sc.db_name, "altworld_t_auth");
    snprintf(sc.mail_outbox, sizeof sc.mail_outbox, "%s", outbox);
    server *srv = server_create(&sc, err, sizeof err);
    CHECK(srv != NULL, "server_create");
    if (!srv) { printf("%s\n", err); return 1; }
    plat_thread *th = plat_thread_create(run, srv);
    int port = server_port(srv);

    /* chiave locale della macchina: creata una volta, stabile, con permessi 0600 */
    char k1[AUTH_KEY_HEX], k2[AUTH_KEY_HEX], other[AUTH_KEY_HEX];
    remove("test/machine.key");
    CHECK(auth_machine_key("test/machine.key", k1) == 0 && auth_valid_machine_key(k1), "chiave generata");
    CHECK(auth_machine_key("test/machine.key", k2) == 0 && strcmp(k1, k2) == 0, "chiave stabile");
#ifndef _WIN32                                 /* su Windows valgono le ACL della cartella */
    struct stat st;
    CHECK(stat("test/machine.key", &st) == 0 && (st.st_mode & 077) == 0, "permessi 0600");
#endif
    remove("test/other.key");
    auth_machine_key("test/other.key", other);
    CHECK(strcmp(k1, other) != 0, "macchine diverse, chiavi diverse");

    cnet *c = cn_open("127.0.0.1", port, err, sizeof err);
    CHECK(c != NULL, "connessione");
    if (!c) goto out;

    /* politica di registrazione */
    CHECK(cn_register(c, "ab", "password1", "a@b.it", k1, err, sizeof err) != 0 && strstr(err, "nome utente"), "nome troppo corto");
    CHECK(cn_register(c, "alice", "corta", "a@b.it", k1, err, sizeof err) != 0 && strstr(err, "password"), "password corta");
    CHECK(cn_register(c, "alice", "password1", "non-una-mail", k1, err, sizeof err) != 0 && strstr(err, "e-mail"), "e-mail non valida");
    CHECK(cn_register(c, "alice", "password1", "a@b.it", "zz", err, sizeof err) != 0 && strstr(err, "chiave"), "chiave non valida");
    CHECK(cn_register(c, "alice", "password1", "alice@example.org", k1, err, sizeof err) == 0, "registrazione di alice");
    CHECK(cn_register(c, "alice", "password2", "altra@example.org", k1, err, sizeof err) != 0 && strstr(err, "gia'"), "nome duplicato");
    CHECK(cn_register(c, "bob12", "password2", "alice@example.org", k1, err, sizeof err) != 0 && strstr(err, "gia'"), "e-mail duplicata");

    /* hash nel database: mai la password o la chiave in chiaro */
    db_account a;
    CHECK(db_account_get(db, "alice", &a) == 1, "account nel database");
    CHECK(strncmp(a.pass_hash, "$6$", 3) == 0 && !strstr(a.pass_hash, "password1"), "password salvata come hash salato");
    CHECK(strncmp(a.machine_hash, "$6$", 3) == 0 && !strstr(a.machine_hash, k1), "chiave macchina salvata come hash");

    /* accesso */
    CHECK(cn_login(c, "alice", "sbagliata1", err, sizeof err) != 0 && strstr(err, "errati"), "password errata");
    CHECK(cn_login(c, "nessuno", "password1", err, sizeof err) != 0 && strstr(err, "errati"), "utente inesistente: stessa risposta");
    CHECK(cn_login(c, "alice", "password1", err, sizeof err) == 0, "accesso riuscito");
    cn_close(c);

    /* blocco dopo 5 errori */
    c = cn_open("127.0.0.1", port, err, sizeof err);
    int locked = 0;
    for (int i = 0; i < 7 && !locked; i++)
        if (cn_login(c, "alice", "sbagliata1", err, sizeof err) != 0 && strstr(err, "troppi")) locked = 1;
    CHECK(locked, "dopo 5 tentativi falliti: pausa");
    CHECK(cn_login(c, "alice", "password1", err, sizeof err) != 0 && strstr(err, "troppi"), "anche la password giusta e' respinta durante la pausa");
    cn_close(c);

    /* reset: da un'altra macchina non parte alcuna e-mail */
    db_exec(db, "UPDATE accounts SET reset_hash=''"); /* nessuna interferenza */
    c = cn_open("127.0.0.1", port, err, sizeof err);
    int before = count_outbox(outbox);
    CHECK(cn_reset_request(c, "alice", other, err, sizeof err) == 0, "risposta generica dal server");
    plat_sleep_ms(100);
    CHECK(count_outbox(outbox) == before, "macchina diversa: nessuna e-mail inviata");
    CHECK(cn_reset_request(c, "nessuno", k1, err, sizeof err) == 0 && count_outbox(outbox) == before, "utente inesistente: stessa risposta, niente e-mail");

    /* dalla macchina giusta: codice per e-mail */
    CHECK(cn_reset_request(c, "alice", k1, err, sizeof err) == 0, "richiesta di reset");
    plat_sleep_ms(100);
    char code[16] = "";
    CHECK(count_outbox(outbox) == before + 1 && read_code(outbox, code, "alice@example.org") == 0, "e-mail con codice a 6 cifre");

    CHECK(cn_reset_confirm(c, "alice", "000000", "nuovapass1", k1, err, sizeof err) != 0, "codice errato");
    CHECK(cn_reset_confirm(c, "alice", code, "nuovapass1", other, err, sizeof err) != 0, "codice giusto ma macchina diversa");
    CHECK(cn_reset_confirm(c, "alice", code, "corta", k1, err, sizeof err) != 0 && strstr(err, "password"), "nuova password non valida");
    CHECK(cn_reset_confirm(c, "alice", code, "nuovapass1", k1, err, sizeof err) == 0, "reset completato");
    CHECK(cn_reset_confirm(c, "alice", code, "ancora-altra1", k1, err, sizeof err) != 0, "il codice vale una volta sola");
    cn_close(c);

    /* la pausa di sicurezza e' per username: usiamo la password nuova su un altro utente per evitare di attenderla */
    CHECK(db_account_get(db, "alice", &a) == 1 && auth_verify("nuovapass1", a.pass_hash) && !auth_verify("password1", a.pass_hash),
          "nel database c'e' la nuova password");

    /* scadenza del codice */
    c = cn_open("127.0.0.1", port, err, sizeof err);
    CHECK(cn_register(c, "carol", "password3", "carol@example.org", k1, err, sizeof err) == 0, "carol");
    CHECK(cn_reset_request(c, "carol", k1, err, sizeof err) == 0, "reset carol");
    plat_sleep_ms(100);
    CHECK(read_code(outbox, code, "carol@example.org") == 0, "codice carol");
    db_exec(db, "UPDATE accounts SET reset_expires = UNIX_TIMESTAMP() - 10 WHERE username='carol'");
    CHECK(cn_reset_confirm(c, "carol", code, "nuovapass2", k1, err, sizeof err) != 0, "codice scaduto");
    cn_close(c);
out:
    server_stop(srv);
    plat_thread_join(th);
    server_destroy(srv);
    db_close(db);
    printf(fails ? "auth: %d FALLITI\n" : "auth: OK\n", fails);
    return fails != 0;
}
