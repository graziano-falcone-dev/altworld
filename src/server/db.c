#include "db.h"
#include "../platform/platform.h"

#include <stdbool.h>
#include <mariadb/mysql.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int safe_token(const char *s, size_t max);

struct altdb {
    MYSQL *my;
    char   err[256];
};

void db_thread_init(void) { mysql_thread_init(); }
void db_thread_end(void)  { mysql_thread_end(); }

altdb *db_open(const db_config *c, char *err, size_t errn)
{
    altdb *db = calloc(1, sizeof *db);
    if (!db) return NULL;
    db->my = mysql_init(NULL);
    if (!db->my) { free(db); return NULL; }
    bool reconnect = 1;
    mysql_options(db->my, MYSQL_OPT_RECONNECT, &reconnect);
    const char *sock = c->socket && c->socket[0] ? c->socket : NULL;
    const char *host = sock ? NULL : (c->host && c->host[0] ? c->host : "127.0.0.1");
    unsigned port = (unsigned)c->port;
    char hp[128];
    const char *colon = sock && !strchr(sock, '/') && !strchr(sock, '\\') ? strrchr(sock, ':') : NULL;
    if (colon && (size_t)(colon - sock) < sizeof hp) {       /* "host:porta": TCP (su Windows non ci sono socket locali) */
        snprintf(hp, sizeof hp, "%.*s", (int)(colon - sock), sock);
        host = hp; port = (unsigned)atoi(colon + 1); sock = NULL;
    }
#ifdef _WIN32
    /* localhost puo' diventare ::1, dove il server spesso non ascolta */
    if (host && !strcmp(host, "localhost")) host = "127.0.0.1";
#endif
    /* Il connettore dalla 3.4 pretende un certificato TLS valido: sulla stessa macchina non serve. */
    my_bool verify = 0;
    if (host && !strcmp(host, "127.0.0.1")) mysql_options(db->my, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &verify);
    if (!mysql_real_connect(db->my, host, c->user, c->pass && c->pass[0] ? c->pass : NULL,
                            c->name && c->name[0] ? c->name : NULL, port, sock, 0)) {
        if (err) snprintf(err, errn, "%s", mysql_error(db->my));
        mysql_close(db->my);
        free(db);
        return NULL;
    }
    mysql_set_character_set(db->my, "utf8mb4");
    return db;
}

void db_close(altdb *db)
{
    if (!db) return;
    mysql_close(db->my);
    free(db);
}

const char *db_error(altdb *db) { return db->err; }

int db_exec(altdb *db, const char *sql)
{
    if (mysql_query(db->my, sql) != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    if (r) mysql_free_result(r);
    return 0;
}

int db_exec_file(altdb *db, const char *path)
{
    size_t sz;
    char *txt = (char *)plat_file_read(path, &sz);
    if (!txt) { snprintf(db->err, sizeof db->err, "file non leggibile: %s", path); return -1; }
    int rc = 0;
    char *stmt = txt;
    for (char *p = txt; *p && rc == 0; p++) {
        if (p[0] == '-' && p[1] == '-') {                 /* commento fino a fine riga */
            while (*p && *p != '\n') *p++ = ' ';
            if (!*p) break;
        }
        if (*p == ';') {
            *p = 0;
            for (char *q = stmt; *q; q++)
                if (*q != ' ' && *q != '\n' && *q != '\r' && *q != '\t') { rc = db_exec(db, stmt); break; }
            stmt = p + 1;
        }
    }
    plat_free(txt);
    return rc;
}

int db_load_world(altdb *db, lworld *lw)
{
    int rows = 0;
    MYSQL_RES *r;
    MYSQL_ROW row;

    if (db_exec(db, "SELECT 1") != 0) return -1;
    if (mysql_query(db->my, "SELECT gx, gy, block_mask FROM cells") != 0) goto fail;
    r = mysql_store_result(db->my);
    while ((row = mysql_fetch_row(r))) { lg_set_block(lw, atoi(row[0]), atoi(row[1]), (uint8_t)atoi(row[2])); rows++; }
    mysql_free_result(r);

    if (mysql_query(db->my, "SELECT gx, gy, kind, name FROM triggers") != 0) goto fail;
    r = mysql_store_result(db->my);
    while ((row = mysql_fetch_row(r))) {
        lg_event_kind k = strcmp(row[2], "step") == 0 ? LG_EV_STEP :
                          strcmp(row[2], "touch") == 0 ? LG_EV_TOUCH : LG_EV_ACTION;
        lg_set_trigger(lw, atoi(row[0]), atoi(row[1]), k, row[3]);
        rows++;
    }
    mysql_free_result(r);

    if (mysql_query(db->my, "SELECT name, layer, blocking, gx, gy FROM objects") != 0) goto fail;
    r = mysql_store_result(db->my);
    while ((row = mysql_fetch_row(r))) {
        int id = lg_obj_create(lw, atoi(row[1]), atoi(row[2]), row[0]);
        if (id) lg_obj_place(lw, id, atoi(row[3]), atoi(row[4]), NULL, NULL);
        rows++;
    }
    mysql_free_result(r);
    return rows;
fail:
    snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
    return -1;
}

static int valid_name(const char *n)
{
    size_t l = strlen(n);
    if (l < 1 || l > 24) return 0;
    for (; *n; n++)
        if (!((*n >= 'a' && *n <= 'z') || (*n >= 'A' && *n <= 'Z') || (*n >= '0' && *n <= '9') || *n == '_')) return 0;
    return 1;
}

int db_character_load(altdb *db, const char *name, db_character *out)
{
    if (!valid_name(name)) return -1;                  /* niente escaping: nomi solo alfanumerici */
    char q[256];
    snprintf(q, sizeof q, "SELECT id, name, gx, gy, dir, incap_start, incap_days, mark_until FROM characters WHERE name='%s'", name);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    int found = 0;
    if (row) {
        out->id = atoi(row[0]);
        snprintf(out->name, sizeof out->name, "%s", row[1]);
        out->gx = atoi(row[2]); out->gy = atoi(row[3]); out->dir = atoi(row[4]);
        out->incap_start = atoll(row[5]); out->incap_days = atof(row[6]); out->mark_until = atoll(row[7]);
        found = 1;
    }
    if (r) mysql_free_result(r);
    return found;
}

int db_character_save(altdb *db, db_character *ch)
{
    if (!valid_name(ch->name)) return -1;
    char q[512];
    snprintf(q, sizeof q,
             "INSERT INTO characters (name, gx, gy, dir, incap_start, incap_days, mark_until) VALUES ('%s', %d, %d, %d, %lld, %f, %lld) "
             "ON DUPLICATE KEY UPDATE gx=VALUES(gx), gy=VALUES(gy), dir=VALUES(dir), "
             "incap_start=VALUES(incap_start), incap_days=VALUES(incap_days), mark_until=VALUES(mark_until)",
             ch->name, ch->gx, ch->gy, ch->dir, ch->incap_start, ch->incap_days, ch->mark_until);
    if (db_exec(db, q) != 0) return -1;
    if (!ch->id) {
        db_character cur;
        if (db_character_load(db, ch->name, &cur) == 1) ch->id = cur.id;
    }
    return 0;
}

int db_stats_load(altdb *db, int char_id, db_stats *o)
{
    char q[256];
    snprintf(q, sizeof q, "INSERT IGNORE INTO character_stats (char_id) VALUES (%d)", char_id);
    if (db_exec(db, q) != 0) return -1;
    snprintf(q, sizeof q, "SELECT strength, agility, dexterity, intellect, luck, steps "
                          "FROM character_stats WHERE char_id=%d", char_id);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    int ok = -1;
    if (row) {
        o->strength = atoi(row[0]); o->agility = atoi(row[1]); o->dexterity = atoi(row[2]);
        o->intellect = atoi(row[3]); o->luck = atoi(row[4]); o->steps = atol(row[5]);
        ok = 0;
    }
    if (r) mysql_free_result(r);
    return ok;
}

int db_stats_save(altdb *db, int char_id, const db_stats *s)
{
    char q[320];
    snprintf(q, sizeof q,
             "UPDATE character_stats SET strength=%d, agility=%d, dexterity=%d, intellect=%d, luck=%d, steps=%ld "
             "WHERE char_id=%d", s->strength, s->agility, s->dexterity, s->intellect, s->luck, s->steps, char_id);
    return db_exec(db, q);
}

int db_skill_load(altdb *db, int char_id, const char *skill, int *level, long *points)
{
    if (!valid_name(skill)) return -1;
    char q[256];
    *level = 0; *points = 0;
    snprintf(q, sizeof q, "SELECT level, points FROM character_skills WHERE char_id=%d AND skill='%s'", char_id, skill);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    if (row) { *level = atoi(row[0]); *points = atol(row[1]); }
    if (r) mysql_free_result(r);
    return 0;
}

int db_skill_save(altdb *db, int char_id, const char *skill, int level, long points)
{
    if (!valid_name(skill)) return -1;
    char q[320];
    snprintf(q, sizeof q,
             "INSERT INTO character_skills (char_id, skill, level, points) VALUES (%d, '%s', %d, %ld) "
             "ON DUPLICATE KEY UPDATE level=VALUES(level), points=VALUES(points)", char_id, skill, level, points);
    return db_exec(db, q);
}

long db_inv_get(altdb *db, int char_id, const char *item)
{
    if (!valid_name(item)) return -1;
    char q[200];
    snprintf(q, sizeof q, "SELECT qty FROM inventory WHERE char_id=%d AND item='%s'", char_id, item);
    if (mysql_query(db->my, q) != 0) return -1;
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    long v = row ? atol(row[0]) : 0;
    if (r) mysql_free_result(r);
    return v;
}

int db_inv_add(altdb *db, int char_id, const char *item, long delta)
{
    if (!valid_name(item)) return -1;
    char q[320];
    if (delta >= 0) {
        snprintf(q, sizeof q,
                 "INSERT INTO inventory (char_id, item, qty) VALUES (%d, '%s', %ld) "
                 "ON DUPLICATE KEY UPDATE qty = qty + VALUES(qty)", char_id, item, delta);
        return db_exec(db, q);
    }
    snprintf(q, sizeof q, "UPDATE inventory SET qty = qty - %ld WHERE char_id=%d AND item='%s' AND qty >= %ld",
             -delta, char_id, item, -delta);
    if (db_exec(db, q) != 0) return -1;
    return mysql_affected_rows(db->my) == 1 ? 0 : -1;
}

int db_item_create(altdb *db, int char_id, const char *kind, const char *material, int level)
{
    if (!valid_name(kind) || !valid_name(material)) return -1;
    char q[256];
    snprintf(q, sizeof q, "INSERT INTO items (char_id, kind, material, level) VALUES (%d, '%s', '%s', %d)",
             char_id, kind, material, level);
    if (db_exec(db, q) != 0) return -1;
    return (int)mysql_insert_id(db->my);
}

int db_item_get(altdb *db, int char_id, int id, db_item *o)
{
    char q[200];
    snprintf(q, sizeof q, "SELECT id, kind, material, level FROM items WHERE id=%d AND char_id=%d", id, char_id);
    if (mysql_query(db->my, q) != 0) return -1;
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    int found = 0;
    if (row) {
        o->id = atoi(row[0]);
        snprintf(o->kind, sizeof o->kind, "%s", row[1]);
        snprintf(o->material, sizeof o->material, "%s", row[2]);
        o->level = atoi(row[3]);
        found = 1;
    }
    if (r) mysql_free_result(r);
    return found;
}

int db_item_delete(altdb *db, int char_id, int id)
{
    char q[160];
    snprintf(q, sizeof q, "DELETE FROM items WHERE id=%d AND char_id=%d", id, char_id);
    if (db_exec(db, q) != 0) return -1;
    return mysql_affected_rows(db->my) == 1 ? 0 : -1;
}

int db_item_set_level(altdb *db, int char_id, int id, int level)
{
    char q[160];
    snprintf(q, sizeof q, "UPDATE items SET level=%d WHERE id=%d AND char_id=%d", level, id, char_id);
    return db_exec(db, q);
}

int db_item_set_equipped(altdb *db, int char_id, int id, int on)
{
    char q[160];
    snprintf(q, sizeof q, "UPDATE items SET equipped=%d WHERE id=%d AND char_id=%d", on ? 1 : 0, id, char_id);
    return db_exec(db, q);
}

int db_items_equipped(altdb *db, int char_id, db_item *out, int max)
{
    char q[200];
    snprintf(q, sizeof q, "SELECT id, kind, material, level FROM items WHERE char_id=%d AND equipped=1 ORDER BY id", char_id);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        out[n].id = atoi(row[0]);
        snprintf(out[n].kind, sizeof out[n].kind, "%s", row[1]);
        snprintf(out[n].material, sizeof out[n].material, "%s", row[2]);
        out[n].level = atoi(row[3]);
        n++;
    }
    if (r) mysql_free_result(r);
    return n;
}

static int list_query(altdb *db, const char *q, db_row_fn fn, void *ctx)
{
    if (mysql_query(db->my, q) != 0) return -1;
    MYSQL_RES *r = mysql_store_result(db->my);
    if (!r) return -1;
    int n = 0;
    MYSQL_ROW row;
    unsigned nf = mysql_num_fields(r);
    while ((row = mysql_fetch_row(r))) {
        fn(ctx, row[0], nf > 1 ? row[1] : "", nf > 2 ? row[2] : "", nf > 3 ? row[3] : "");
        n++;
    }
    mysql_free_result(r);
    return n;
}

int db_inv_list(altdb *db, int char_id, db_row_fn fn, void *ctx)
{
    char q[160];
    snprintf(q, sizeof q, "SELECT item, qty FROM inventory WHERE char_id=%d AND qty > 0 ORDER BY item", char_id);
    return list_query(db, q, fn, ctx);
}

int db_items_list(altdb *db, int char_id, db_row_fn fn, void *ctx)
{
    char q[160];
    snprintf(q, sizeof q, "SELECT id, kind, material, level FROM items WHERE char_id=%d ORDER BY id", char_id);
    return list_query(db, q, fn, ctx);
}

static long query_long(altdb *db, const char *q)
{
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    long v = row && row[0] ? atol(row[0]) : 0;
    if (r) mysql_free_result(r);
    return v;
}

int db_item_gem_count(altdb *db, int item_id)
{
    char q[120];
    snprintf(q, sizeof q, "SELECT COUNT(*) FROM item_gems WHERE item_id=%d", item_id);
    return (int)query_long(db, q);
}

int db_item_gem_add(altdb *db, int item_id, const char *gem)
{
    if (!valid_name(gem)) return -1;
    char q[256];
    snprintf(q, sizeof q, "SELECT COALESCE(MAX(slot)+1, 0) FROM item_gems WHERE item_id=%d", item_id);
    long slot = query_long(db, q);
    if (slot < 0) return -1;
    snprintf(q, sizeof q, "INSERT INTO item_gems (item_id, slot, gem) VALUES (%d, %ld, '%s')", item_id, slot, gem);
    return db_exec(db, q);
}

int db_item_gems_list(altdb *db, int char_id, db_row_fn fn, void *ctx)
{
    char q[256];
    snprintf(q, sizeof q, "SELECT g.item_id, g.slot, g.gem FROM item_gems g JOIN items i ON i.id = g.item_id "
                          "WHERE i.char_id=%d ORDER BY g.item_id, g.slot", char_id);
    return list_query(db, q, fn, ctx);
}

typedef struct { char gem[16][32]; int n; } gem_buf;     /* al massimo 10 pietre (acciaio prezioso livello 5) */
static void collect_gem(void *x, const char *a, const char *b, const char *c, const char *d)
{
    (void)a; (void)c; (void)d;
    gem_buf *g = x;
    if (g->n < 16) snprintf(g->gem[g->n++], 32, "%s", b);
}

int db_item_gems_get(altdb *db, int item_id, char (*out)[32], int max)
{
    char q[160];
    gem_buf g = { .n = 0 };
    snprintf(q, sizeof q, "SELECT slot, gem FROM item_gems WHERE item_id=%d ORDER BY slot", item_id);
    if (list_query(db, q, collect_gem, &g) < 0) return -1;
    int n = g.n < max ? g.n : max;
    for (int i = 0; i < n; i++) snprintf(out[i], 32, "%s", g.gem[i]);
    return n;
}

int db_item_gems_move(altdb *db, int char_id, int from, int to, int to_slots)
{
    char q[200];
    gem_buf g = { .n = 0 };
    snprintf(q, sizeof q, "SELECT slot, gem FROM item_gems WHERE item_id=%d ORDER BY slot", from);
    if (list_query(db, q, collect_gem, &g) < 0) return -1;
    int have = db_item_gem_count(db, to), moved = 0;
    for (int i = 0; i < g.n; i++) {
        if (have < to_slots && db_item_gem_add(db, to, g.gem[i]) == 0) { have++; moved++; continue; }
        char key[40];
        snprintf(key, sizeof key, "gem_%s", g.gem[i]);
        db_inv_add(db, char_id, key, 1);
    }
    snprintf(q, sizeof q, "DELETE FROM item_gems WHERE item_id=%d", from);
    db_exec(db, q);
    return moved;
}

static int valid_config(const char *c)
{
    size_t l = strlen(c);
    if (l < 1 || l > 255) return 0;
    for (; *c; c++) if (!((*c >= 'a' && *c <= 'z') || *c == '_' || *c == ',')) return 0;
    return 1;
}

typedef struct { db_composite *out; int found; } comp_ctx;
static void row_comp(void *x, const char *a, const char *b, const char *c, const char *d)
{
    comp_ctx *k = x;
    k->out->id = atoi(a);
    k->out->gems = atoi(b);
    snprintf(k->out->name, sizeof k->out->name, "%s", c ? c : "");
    snprintf(k->out->config, sizeof k->out->config, "%s", d ? d : "");
    k->found = 1;
}

int db_composite_find(altdb *db, const char *config, db_composite *out)
{
    if (!valid_config(config)) return -1;
    char q[400];
    comp_ctx k = { out, 0 };
    snprintf(q, sizeof q, "SELECT id, gems, name, config FROM composite_gems WHERE config='%s'", config);
    if (list_query(db, q, row_comp, &k) < 0) return -1;
    return k.found;
}

int db_composite_get(altdb *db, int id, db_composite *out)
{
    char q[160];
    comp_ctx k = { out, 0 };
    snprintf(q, sizeof q, "SELECT id, gems, name, config FROM composite_gems WHERE id=%d", id);
    if (list_query(db, q, row_comp, &k) < 0) return -1;
    return k.found;
}

int db_composite_create(altdb *db, db_composite *in)
{
    if (!valid_config(in->config) || (in->name[0] && !valid_name(in->name))) return -1;
    char q[480];
    snprintf(q, sizeof q, "INSERT IGNORE INTO composite_gems (config, gems, name, creator_id) VALUES ('%s', %d, '%s', %d)",
             in->config, in->gems, in->name, in->creator_id);
    if (db_exec(db, q) != 0) return -1;
    db_composite got;
    if (db_composite_find(db, in->config, &got) != 1) return -1;
    *in = got;
    return got.id;
}

int db_composites_list(altdb *db, int char_id, db_row_fn fn, void *ctx)
{
    char q[600];
    snprintf(q, sizeof q, "SELECT id, gems, name, config FROM composite_gems WHERE "
                          "CONCAT('gem_c', id) IN (SELECT item FROM inventory WHERE char_id=%d AND qty > 0) OR "
                          "CONCAT('c', id) IN (SELECT g.gem FROM item_gems g JOIN items i ON i.id = g.item_id "
                          "WHERE i.char_id=%d) ORDER BY id", char_id, char_id);
    return list_query(db, q, fn, ctx);
}

int db_composite_name_used(altdb *db, const char *name)
{
    if (!valid_name(name)) return -1;
    char q[160];
    snprintf(q, sizeof q, "SELECT COUNT(*) FROM composite_gems WHERE name='%s'", name);
    long n = query_long(db, q);
    return n < 0 ? -1 : n > 0;
}

int db_items_count(altdb *db, int char_id, const char *kind_not)
{
    if (!valid_name(kind_not)) return -1;
    char q[200];
    snprintf(q, sizeof q, "SELECT COUNT(*) FROM items WHERE char_id=%d AND kind<>'%s'", char_id, kind_not);
    return (int)query_long(db, q);
}

int db_best_bag_level(altdb *db, int char_id)
{
    char q[160];
    snprintf(q, sizeof q, "SELECT MAX(level) FROM items WHERE char_id=%d AND kind='bag'", char_id);
    return (int)query_long(db, q);
}

int db_npc_create(altdb *db, db_npc *n)
{
    if (!valid_name(n->name)) return -1;
    char q[600];
    snprintf(q, sizeof q, "INSERT INTO npcs (owner_id, name, type, loyalty, companion, care, care_since, follow, "
                          "hp, resistance, agility, task, task_since) "
                          "VALUES (%d, '%s', %d, %f, %d, %d, %lld, %d, %f, %f, %f, %d, %lld)",
             n->owner_id, n->name, n->type, n->loyalty, n->companion, n->care, n->care_since, n->follow,
             n->hp, n->resistance, n->agility, n->task, n->task_since);
    if (db_exec(db, q) != 0) return -1;
    n->id = (int)mysql_insert_id(db->my);
    return 0;
}

int db_npcs_load(altdb *db, int owner_id, db_npc *out, int max)
{
    char q[300];
    snprintf(q, sizeof q, "SELECT id, owner_id, name, type, loyalty, companion, care, care_since, follow, "
                          "hp, resistance, agility, task, task_since FROM npcs WHERE owner_id=%d ORDER BY id", owner_id);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        db_npc *o = &out[n++];
        o->id = atoi(row[0]); o->owner_id = atoi(row[1]);
        snprintf(o->name, sizeof o->name, "%s", row[2]);
        o->type = atoi(row[3]); o->loyalty = atof(row[4]); o->companion = atoi(row[5]);
        o->care = atoi(row[6]); o->care_since = atoll(row[7]); o->follow = atoi(row[8]);
        o->hp = atof(row[9]); o->resistance = atof(row[10]); o->agility = atof(row[11]);
        o->task = atoi(row[12]); o->task_since = atoll(row[13]);
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_npc_save(altdb *db, const db_npc *n)
{
    char q[500];
    snprintf(q, sizeof q, "UPDATE npcs SET loyalty=%f, companion=%d, care=%d, care_since=%lld, follow=%d, type=%d, "
                          "hp=%f, resistance=%f, agility=%f, task=%d, task_since=%lld WHERE id=%d AND owner_id=%d",
             n->loyalty, n->companion, n->care, n->care_since, n->follow, n->type,
             n->hp, n->resistance, n->agility, n->task, n->task_since, n->id, n->owner_id);
    return db_exec(db, q);
}

int db_npc_delete(altdb *db, int owner_id, int id)
{
    char q[160];
    snprintf(q, sizeof q, "DELETE FROM npcs WHERE id=%d AND owner_id=%d", id, owner_id);
    if (db_exec(db, q) != 0) return -1;
    return mysql_affected_rows(db->my) == 1 ? 0 : -1;
}

int db_garden_owner(altdb *db, int gx, int gy)
{
    char q[160];
    snprintf(q, sizeof q, "SELECT COALESCE(MAX(owner_id), -1) FROM garden_cells WHERE gx=%d AND gy=%d", gx, gy);
    return (int)query_long(db, q);
}

int db_plants_load(altdb *db, db_plant *out, int max)
{
    if (mysql_query(db->my, "SELECT id, gx, gy, species, owner_id, sown, last_harvest FROM plants ORDER BY id") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        db_plant *p = &out[n++];
        p->id = atoi(row[0]); p->gx = atoi(row[1]); p->gy = atoi(row[2]);
        snprintf(p->species, sizeof p->species, "%s", row[3]);
        p->owner_id = atoi(row[4]); p->sown = atoll(row[5]); p->last_harvest = atoll(row[6]);
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_plant_create(altdb *db, db_plant *p)
{
    if (!valid_name(p->species)) return -1;
    char q[300];
    snprintf(q, sizeof q, "INSERT INTO plants (gx, gy, species, owner_id, sown, last_harvest) VALUES (%d, %d, '%s', %d, %lld, %lld)",
             p->gx, p->gy, p->species, p->owner_id, p->sown, p->last_harvest);
    if (db_exec(db, q) != 0) return -1;
    p->id = (int)mysql_insert_id(db->my);
    return 0;
}

int db_plant_set_harvest(altdb *db, int id, long long when)
{
    char q[160];
    snprintf(q, sizeof q, "UPDATE plants SET last_harvest=%lld WHERE id=%d", when, id);
    return db_exec(db, q);
}

int db_plant_delete(altdb *db, int id)
{
    char q[120];
    snprintf(q, sizeof q, "DELETE FROM plants WHERE id=%d", id);
    return db_exec(db, q);
}

int db_properties_load(altdb *db, db_property *out, int max)
{
    if (mysql_query(db->my, "SELECT id, owner_id, guardian_npc, name, guard_hash FROM properties ORDER BY id") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        db_property *p = &out[n++];
        p->id = atoi(row[0]); p->owner_id = atoi(row[1]); p->guardian_npc = atoi(row[2]);
        snprintf(p->name, sizeof p->name, "%s", row[3]);
        snprintf(p->guard_hash, sizeof p->guard_hash, "%s", row[4]);
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_property_cells_load(altdb *db, db_property_cell *out, int max)
{
    if (mysql_query(db->my, "SELECT gx, gy, property_id FROM property_cells") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        out[n].gx = atoi(row[0]); out[n].gy = atoi(row[1]); out[n].property_id = atoi(row[2]);
        n++;
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_property_set_guard(altdb *db, int id, int npc_id, const char *hash)
{
    if (hash[0] && !safe_token(hash, 127)) return -1;
    char q[300];
    snprintf(q, sizeof q, "UPDATE properties SET guardian_npc=%d, guard_hash='%s' WHERE id=%d", npc_id, hash, id);
    return db_exec(db, q);
}

int db_character_id(altdb *db, const char *name)
{
    if (!valid_name(name)) return 0;
    char q[160];
    snprintf(q, sizeof q, "SELECT COALESCE(MAX(id), 0) FROM characters WHERE name='%s'", name);
    return (int)query_long(db, q);
}

int db_resources_load(altdb *db, db_resource *out, int max)
{
    if (mysql_query(db->my, "SELECT id, gx, gy, kind, planted, regrow_at, respawn_s FROM resources ORDER BY id") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        db_resource *o = &out[n++];
        o->id = atoi(row[0]); o->gx = atoi(row[1]); o->gy = atoi(row[2]);
        snprintf(o->kind, sizeof o->kind, "%s", row[3]);
        o->planted = atoll(row[4]); o->regrow_at = atoll(row[5]); o->respawn_s = atoi(row[6]);
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_resource_save(altdb *db, const db_resource *r)
{
    char q[200];
    snprintf(q, sizeof q, "UPDATE resources SET planted=%lld, regrow_at=%lld WHERE id=%d", r->planted, r->regrow_at, r->id);
    return db_exec(db, q);
}

int db_ground_drop_all(altdb *db, int char_id, int gx, int gy, long long now)
{
    char q[400];
    snprintf(q, sizeof q, "INSERT INTO ground_items (gx, gy, item, qty, owner_id, dropped_at) "
                          "SELECT %d, %d, item, qty, char_id, %lld FROM inventory WHERE char_id=%d AND qty > 0",
             gx, gy, now, char_id);
    if (db_exec(db, q) != 0) return -1;
    int n = (int)mysql_affected_rows(db->my);
    snprintf(q, sizeof q, "DELETE FROM inventory WHERE char_id=%d", char_id);
    if (db_exec(db, q) != 0) return -1;
    return n;
}

int db_ground_take(altdb *db, int char_id, int gx, int gy)
{
    char q[400];
    if (db_exec(db, "START TRANSACTION") != 0) return -1;
    snprintf(q, sizeof q, "INSERT INTO inventory (char_id, item, qty) SELECT %d, item, SUM(qty) FROM ground_items "
                          "WHERE gx=%d AND gy=%d GROUP BY item ON DUPLICATE KEY UPDATE qty = qty + VALUES(qty)",
             char_id, gx, gy);
    if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
    snprintf(q, sizeof q, "DELETE FROM ground_items WHERE gx=%d AND gy=%d", gx, gy);
    if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
    int n = (int)mysql_affected_rows(db->my);
    if (db_exec(db, "COMMIT") != 0) return -1;
    return n;
}

int db_ground_count(altdb *db, int gx, int gy)
{
    char q[160];
    snprintf(q, sizeof q, "SELECT COUNT(*) FROM ground_items WHERE gx=%d AND gy=%d", gx, gy);
    return (int)query_long(db, q);
}

int db_ground_counts(altdb *db, db_row_fn fn, void *ctx)
{
    return list_query(db, "SELECT gx, gy, COUNT(*) FROM ground_items GROUP BY gx, gy", fn, ctx);
}

int db_ground_expire(altdb *db, long long before)
{
    char q[160];
    snprintf(q, sizeof q, "DELETE FROM ground_items WHERE dropped_at < %lld", before);
    if (db_exec(db, q) != 0) return -1;
    return (int)mysql_affected_rows(db->my);
}

int db_spawns_load(altdb *db, db_spawn *out, int max)
{
    if (mysql_query(db->my, "SELECT gx, gy, kind, count, level, respawn_s FROM spawns") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        out[n].gx = atoi(row[0]); out[n].gy = atoi(row[1]);
        snprintf(out[n].kind, sizeof out[n].kind, "%s", row[2]);
        out[n].count = atoi(row[3]); out[n].level = atoi(row[4]); out[n].respawn_s = atoi(row[5]);
        n++;
    }
    if (r) mysql_free_result(r);
    return n;
}

int db_character_wipe(altdb *db, int id)
{
    static const char *T[] = { "character_stats", "character_skills", "inventory", "items" };
    char q[160];
    snprintf(q, sizeof q, "DELETE g FROM item_gems g JOIN items i ON i.id = g.item_id WHERE i.char_id=%d", id);
    if (db_exec(db, q) != 0) return -1;
    snprintf(q, sizeof q, "DELETE FROM npcs WHERE owner_id=%d", id);
    if (db_exec(db, q) != 0) return -1;
    for (int i = 0; i < 4; i++) {
        snprintf(q, sizeof q, "DELETE FROM %s WHERE char_id=%d", T[i], id);
        if (db_exec(db, q) != 0) return -1;
    }
    snprintf(q, sizeof q, "DELETE FROM characters WHERE id=%d", id);
    return db_exec(db, q);
}

/* Gli hash di crypt contengono '$', '.', '/', cifre e lettere: nessun carattere da proteggere,
 * ma per sicurezza si verifica l'alfabeto prima di inserirli in una query. */
static int safe_token(const char *s, size_t max)
{
    size_t l = strlen(s);
    if (l == 0 || l > max) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') ||
              *s == '$' || *s == '.' || *s == '/' || *s == '=' || *s == '_')) return 0;
    return 1;
}

static int safe_email(const char *s)
{
    size_t l = strlen(s);
    if (l == 0 || l > 80) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("._%+-@", *s))) return 0;
    return 1;
}

int db_account_create(altdb *db, const char *user, const char *ph, const char *email, const char *mh)
{
    if (!valid_name(user) || !safe_token(ph, 127) || !safe_token(mh, 127) || !safe_email(email)) return -1;
    char q[700];
    snprintf(q, sizeof q, "INSERT INTO accounts (username, pass_hash, email, machine_hash) VALUES ('%s','%s','%s','%s')",
             user, ph, email, mh);
    if (mysql_query(db->my, q) != 0) {
        if (mysql_errno(db->my) == 1062) return -2;       /* duplicato */
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    return 0;
}

int db_account_get(altdb *db, const char *user, db_account *o)
{
    if (!valid_name(user)) return 0;
    char q[300];
    snprintf(q, sizeof q, "SELECT id, username, pass_hash, email, machine_hash, reset_hash, reset_expires, reset_tries "
                          "FROM accounts WHERE username='%s'", user);
    if (mysql_query(db->my, q) != 0) { snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my)); return -1; }
    MYSQL_RES *r = mysql_store_result(db->my);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    int found = 0;
    if (row) {
        memset(o, 0, sizeof *o);
        o->id = atoi(row[0]);
        snprintf(o->username, sizeof o->username, "%s", row[1]);
        snprintf(o->pass_hash, sizeof o->pass_hash, "%s", row[2]);
        snprintf(o->email, sizeof o->email, "%s", row[3]);
        snprintf(o->machine_hash, sizeof o->machine_hash, "%s", row[4]);
        snprintf(o->reset_hash, sizeof o->reset_hash, "%s", row[5]);
        o->reset_expires = atoll(row[6]);
        o->reset_tries = atoi(row[7]);
        found = 1;
    }
    if (r) mysql_free_result(r);
    return found;
}

int db_account_set_password(altdb *db, const char *user, const char *ph)
{
    if (!valid_name(user) || !safe_token(ph, 127)) return -1;
    char q[400];
    snprintf(q, sizeof q, "UPDATE accounts SET pass_hash='%s', reset_hash='', reset_expires=0, reset_tries=0 "
                          "WHERE username='%s'", ph, user);
    return db_exec(db, q);
}

int db_account_set_reset(altdb *db, const char *user, const char *ch, long long expires, int tries)
{
    if (!valid_name(user) || !safe_token(ch, 127)) return -1;
    char q[400];
    snprintf(q, sizeof q, "UPDATE accounts SET reset_hash='%s', reset_expires=%lld, reset_tries=%d WHERE username='%s'",
             ch, expires, tries, user);
    return db_exec(db, q);
}

int db_account_reset_tries(altdb *db, const char *user, int tries)
{
    if (!valid_name(user)) return -1;
    char q[160];
    snprintf(q, sizeof q, "UPDATE accounts SET reset_tries=%d WHERE username='%s'", tries, user);
    return db_exec(db, q);
}

int db_safe_zones_load(altdb *db, db_safezone *out, int max)
{
    if (mysql_query(db->my, "SELECT x1, y1, x2, y2, name FROM safe_zones ORDER BY id") != 0) {
        snprintf(db->err, sizeof db->err, "%s", mysql_error(db->my));
        return -1;
    }
    MYSQL_RES *r = mysql_store_result(db->my);
    int n = 0;
    MYSQL_ROW row;
    while (r && n < max && (row = mysql_fetch_row(r))) {
        out[n].x1 = atoi(row[0]); out[n].y1 = atoi(row[1]); out[n].x2 = atoi(row[2]); out[n].y2 = atoi(row[3]);
        snprintf(out[n].name, sizeof out[n].name, "%s", row[4] ? row[4] : "");
        n++;
    }
    if (r) mysql_free_result(r);
    return n;
}

/* Monete e chiavi non occupano posti (stessa condizione in db_slots_used e db_ground_take_limited). */
#define FREE_ITEM_SQL "(item = 'coin' OR item LIKE 'key\\_%%')"

int db_slots_used(altdb *db, int char_id)
{
    char q[400];
    snprintf(q, sizeof q, "SELECT (SELECT COUNT(*) FROM inventory WHERE char_id=%d AND qty > 0 AND NOT " FREE_ITEM_SQL
                          ") + (SELECT COUNT(*) FROM items WHERE char_id=%d AND equipped=0)", char_id, char_id);
    return (int)query_long(db, q);
}

typedef struct { int *v; int n, max; } int_list;
static void row_int(void *ctx, const char *a, const char *b, const char *c, const char *d)
{
    (void)b; (void)c; (void)d;
    int_list *l = ctx;
    if (l->n < l->max) l->v[l->n++] = atoi(a);
}

int db_bags_equipped(altdb *db, int char_id, int *levels, int max)
{
    char q[200];
    snprintf(q, sizeof q, "SELECT level FROM items WHERE char_id=%d AND kind='bag' AND equipped=1 ORDER BY level DESC "
                          "LIMIT %d", char_id, max);
    int_list l = { levels, 0, max };
    if (list_query(db, q, row_int, &l) < 0) return 0;
    return l.n;
}

int db_ground_add(altdb *db, int owner_id, int gx, int gy, const char *item, long qty, long long now)
{
    if (!valid_name(item) || qty <= 0) return -1;
    char q[320];
    snprintf(q, sizeof q, "INSERT INTO ground_items (gx, gy, item, qty, owner_id, dropped_at) VALUES (%d, %d, '%s', %ld, "
                          "%d, %lld)", gx, gy, item, qty, owner_id, now);
    return db_exec(db, q);
}

typedef struct { char name[16][48]; int n; } name_list;
static void row_name(void *ctx, const char *a, const char *b, const char *c, const char *d)
{
    (void)b; (void)c; (void)d;
    name_list *l = ctx;
    if (l->n < 16) snprintf(l->name[l->n++], 48, "%s", a);
}

int db_ground_take_limited(altdb *db, int char_id, int gx, int gy, int new_kinds, int *left)
{
    char q[700];
    int n = 0;
    if (left) *left = 0;
    if (db_exec(db, "START TRANSACTION") != 0) return -1;
    /* voci gia' in borsa, monete e chiavi */
    const char *cond = "gx=%d AND gy=%d AND (" FREE_ITEM_SQL " OR item IN (SELECT item FROM inventory WHERE char_id=%d AND qty > 0))";
    char where[400];
    snprintf(where, sizeof where, cond, gx, gy, char_id);
    snprintf(q, sizeof q, "INSERT INTO inventory (char_id, item, qty) SELECT %d, item, SUM(qty) FROM ground_items WHERE %s "
                          "GROUP BY item ON DUPLICATE KEY UPDATE qty = qty + VALUES(qty)", char_id, where);
    if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
    snprintf(q, sizeof q, "DELETE FROM ground_items WHERE %s", where);
    if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
    n = (int)mysql_affected_rows(db->my);
    /* voci nuove, finche' c'e' posto */
    name_list nl = { .n = 0 };
    snprintf(q, sizeof q, "SELECT DISTINCT item FROM ground_items WHERE gx=%d AND gy=%d ORDER BY item", gx, gy);
    list_query(db, q, row_name, &nl);
    for (int i = 0; i < nl.n; i++) {
        if (i >= new_kinds) { if (left) (*left)++; continue; }
        if (!valid_name(nl.name[i])) continue;
        snprintf(q, sizeof q, "INSERT INTO inventory (char_id, item, qty) SELECT %d, item, SUM(qty) FROM ground_items "
                              "WHERE gx=%d AND gy=%d AND item='%s' GROUP BY item ON DUPLICATE KEY UPDATE qty = qty + "
                              "VALUES(qty)", char_id, gx, gy, nl.name[i]);
        if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
        snprintf(q, sizeof q, "DELETE FROM ground_items WHERE gx=%d AND gy=%d AND item='%s'", gx, gy, nl.name[i]);
        if (db_exec(db, q) != 0) { db_exec(db, "ROLLBACK"); return -1; }
        n += (int)mysql_affected_rows(db->my);
    }
    if (db_exec(db, "COMMIT") != 0) return -1;
    return n;
}
