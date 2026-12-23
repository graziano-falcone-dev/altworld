#define _POSIX_C_SOURCE 200809L
#include "evfile.h"
#include "../platform/platform.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *KIND_NAME[LG_EV_COUNT] = { "step", "touch", "action" };

static int valid_ident(const char *s)
{
    if (!*s) return 0;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_') return 0;
    return 1;
}

int ev_resource_kind_ok(const char *k)
{
    return !strcmp(k, "albero") || !strcmp(k, "quercia") || !strcmp(k, "roccia");
}

int ev_load(evfile *e, const char *path)
{
    size_t sz;
    char *txt = (char *)plat_file_read(path, &sz);
    if (!txt) return -1;
    int lineno = 0, bad = 0;
    char *save, *line = strtok_r(txt, "\n", &save);
    for (; line && !bad; line = strtok_r(NULL, "\n", &save)) {
        lineno++;
        while (isspace((unsigned char)*line)) line++;
        if (!*line || *line == '#') continue;
        int a, b, c, d, f, n;
        char w1[64], w2[64];
        if (sscanf(line, "block %d %d %d", &a, &b, &c) == 3) {
            if (e->n_blocks >= EV_MAX || c < 0 || c > 255) { bad = lineno; break; }
            e->blocks[e->n_blocks++] = (ev_block){ a, b, c };
        } else if (sscanf(line, "trigger %d %d %63s %63s", &a, &b, w1, w2) == 4) {
            int k = -1;
            for (int i = 0; i < LG_EV_COUNT; i++) if (strcmp(w1, KIND_NAME[i]) == 0) k = i;
            if (e->n_triggers >= EV_MAX || k < 0 || !valid_ident(w2) || strlen(w2) >= LG_NAME_MAX) { bad = lineno; break; }
            ev_trigger *t = &e->triggers[e->n_triggers++];
            t->gx = a; t->gy = b; t->kind = k; snprintf(t->name, sizeof t->name, "%s", w2);
        } else if (sscanf(line, "object %63s %d %d %d %d", w1, &a, &b, &c, &d) == 5) {
            if (e->n_objects >= EV_MAX || !valid_ident(w1) || strlen(w1) >= LG_NAME_MAX || a < 0 || a >= LG_LAYERS) { bad = lineno; break; }
            ev_object *o = &e->objects[e->n_objects++];
            snprintf(o->name, sizeof o->name, "%s", w1);
            o->layer = a; o->blocking = b != 0; o->gx = c; o->gy = d;
        } else if (sscanf(line, "spawn %d %d %31s %d %d %d", &a, &b, w1, &c, &d, &f) == 6) {
            if (e->n_spawns >= EV_MAX || !valid_ident(w1) || c < 1 || c > 255 || f < 0) { bad = lineno; break; }
            ev_spawn *s = &e->spawns[e->n_spawns++];
            s->gx = a; s->gy = b; s->count = c; s->level = d; s->respawn_s = f;
            snprintf(s->kind, sizeof s->kind, "%.31s", w1);
        } else if (sscanf(line, "garden %d %d %d", &a, &b, &c) == 3) {
            if (e->n_gardens >= EV_MAX || c < 0) { bad = lineno; break; }
            e->gardens[e->n_gardens++] = (ev_garden){ a, b, c };
        } else if (sscanf(line, "resource %d %d %15s %d %d", &a, &b, w1, &c, &d) == 5) {
            if (e->n_resources >= EV_MAX || !ev_resource_kind_ok(w1) || c < 0 || d < 0) { bad = lineno; break; }
            ev_resource *r = &e->resources[e->n_resources++];
            r->gx = a; r->gy = b; r->age = c; r->respawn_s = d; snprintf(r->kind, sizeof r->kind, "%.15s", w1);
        } else if (sscanf(line, "scatter %d %d %15s %d %d", &a, &b, w1, &c, &d) == 5) {
            if (e->n_scatters >= 64 || !ev_resource_kind_ok(w1) || c < 0 || c > 100 || d < 0 || a < 0 || b < 0) { bad = lineno; break; }
            ev_scatter *sc = &e->scatters[e->n_scatters++];
            sc->mx = a; sc->my = b; sc->percent = c; sc->respawn_s = d; snprintf(sc->kind, sizeof sc->kind, "%.15s", w1);
        } else if (sscanf(line, "property %d %23s %23s", &a, w1, w2) == 3) {
            if (e->n_props >= 64 || a <= 0 || !valid_ident(w1) || !valid_ident(w2)) { bad = lineno; break; }
            ev_property *pr = &e->props[e->n_props++];
            pr->id = a; snprintf(pr->name, sizeof pr->name, "%.23s", w1); snprintf(pr->owner, sizeof pr->owner, "%.23s", w2);
        } else if (sscanf(line, "safezone %d %d %d %d %23s", &a, &b, &c, &d, w1) == 5) {
            if (e->n_safezones >= 64 || c < a || d < b || !valid_ident(w1)) { bad = lineno; break; }
            ev_safezone *z = &e->safezones[e->n_safezones++];
            z->x1 = a; z->y1 = b; z->x2 = c; z->y2 = d; snprintf(z->name, sizeof z->name, "%.23s", w1);
        } else if (sscanf(line, "door %d %d %d", &a, &b, &c) == 3) {
            if (e->n_doors >= EV_MAX || c <= 0) { bad = lineno; break; }
            e->doors[e->n_doors++] = (ev_door){ a, b, c };
        } else {
            bad = lineno;
        }
        (void)n;
    }
    plat_free(txt);
    return bad;
}

int ev_save(const evfile *e, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "# eventi mappa (coordinate globali)\n");
    for (int i = 0; i < e->n_blocks; i++)
        fprintf(f, "block %d %d %d\n", e->blocks[i].gx, e->blocks[i].gy, e->blocks[i].mask);
    for (int i = 0; i < e->n_triggers; i++)
        fprintf(f, "trigger %d %d %s %s\n", e->triggers[i].gx, e->triggers[i].gy, KIND_NAME[e->triggers[i].kind], e->triggers[i].name);
    for (int i = 0; i < e->n_objects; i++)
        fprintf(f, "object %s %d %d %d %d\n", e->objects[i].name, e->objects[i].layer, e->objects[i].blocking, e->objects[i].gx, e->objects[i].gy);
    for (int i = 0; i < e->n_spawns; i++)
        fprintf(f, "spawn %d %d %s %d %d %d\n", e->spawns[i].gx, e->spawns[i].gy, e->spawns[i].kind, e->spawns[i].count, e->spawns[i].level, e->spawns[i].respawn_s);
    for (int i = 0; i < e->n_gardens; i++)
        fprintf(f, "garden %d %d %d\n", e->gardens[i].gx, e->gardens[i].gy, e->gardens[i].owner);
    for (int i = 0; i < e->n_resources; i++)
        fprintf(f, "resource %d %d %s %d %d\n", e->resources[i].gx, e->resources[i].gy, e->resources[i].kind,
                e->resources[i].age, e->resources[i].respawn_s);
    for (int i = 0; i < e->n_scatters; i++)
        fprintf(f, "scatter %d %d %s %d %d\n", e->scatters[i].mx, e->scatters[i].my, e->scatters[i].kind,
                e->scatters[i].percent, e->scatters[i].respawn_s);
    for (int i = 0; i < e->n_props; i++)
        fprintf(f, "property %d %s %s\n", e->props[i].id, e->props[i].name, e->props[i].owner);
    for (int i = 0; i < e->n_doors; i++)
        fprintf(f, "door %d %d %d\n", e->doors[i].gx, e->doors[i].gy, e->doors[i].prop);
    for (int i = 0; i < e->n_safezones; i++)
        fprintf(f, "safezone %d %d %d %d %s\n", e->safezones[i].x1, e->safezones[i].y1, e->safezones[i].x2,
                e->safezones[i].y2, e->safezones[i].name);
    return fclose(f) == 0 ? 0 : -1;
}

void ev_apply(const evfile *e, lworld *lw)
{
    for (int i = 0; i < e->n_blocks; i++) lg_set_block(lw, e->blocks[i].gx, e->blocks[i].gy, (uint8_t)e->blocks[i].mask);
    for (int i = 0; i < e->n_triggers; i++) lg_set_trigger(lw, e->triggers[i].gx, e->triggers[i].gy, (lg_event_kind)e->triggers[i].kind, e->triggers[i].name);
    for (int i = 0; i < e->n_objects; i++) {
        int id = lg_obj_create(lw, e->objects[i].layer, e->objects[i].blocking, e->objects[i].name);
        if (id) lg_obj_place(lw, id, e->objects[i].gx, e->objects[i].gy, NULL, NULL);
    }
}

int ev_clear_cell(evfile *e, int gx, int gy)
{
    int n = 0;
#define DROP(arr, cnt) do { for (int i = 0; i < e->cnt; ) { \
        if (e->arr[i].gx == gx && e->arr[i].gy == gy) { e->arr[i] = e->arr[--e->cnt]; n++; } else i++; } } while (0)
    DROP(blocks, n_blocks); DROP(gardens, n_gardens); DROP(resources, n_resources); DROP(doors, n_doors);
#undef DROP
    return n;
}

/* Riquadro gia' occupato da una voce del file (per lo scatter). */
static int cell_used(const evfile *e, int gx, int gy)
{
    for (int i = 0; i < e->n_blocks; i++) if (e->blocks[i].gx == gx && e->blocks[i].gy == gy) return 1;
    for (int i = 0; i < e->n_objects; i++) if (e->objects[i].gx == gx && e->objects[i].gy == gy) return 1;
    for (int i = 0; i < e->n_triggers; i++) if (e->triggers[i].gx == gx && e->triggers[i].gy == gy) return 1;
    for (int i = 0; i < e->n_gardens; i++) if (e->gardens[i].gx == gx && e->gardens[i].gy == gy) return 1;
    for (int i = 0; i < e->n_resources; i++) if (e->resources[i].gx == gx && e->resources[i].gy == gy) return 1;
    for (int i = 0; i < e->n_doors; i++) if (e->doors[i].gx == gx && e->doors[i].gy == gy) return 1;
    for (int i = 0; i < e->n_spawns; i++) if (e->spawns[i].gx == gx && e->spawns[i].gy == gy) return 1;
    return 0;
}

static unsigned cell_hash(int gx, int gy, const char *kind)
{
    unsigned h = 2166136261u;
    h = (h ^ (unsigned)gx) * 16777619u;
    h = (h ^ (unsigned)gy) * 16777619u;
    for (; *kind; kind++) h = (h ^ (unsigned char)*kind) * 16777619u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

void ev_to_sql(const evfile *e, FILE *o)
{
    for (int i = 0; i < e->n_blocks; i++)
        fprintf(o, "INSERT INTO cells (gx, gy, block_mask) VALUES (%d, %d, %d) ON DUPLICATE KEY UPDATE block_mask=VALUES(block_mask);\n",
                e->blocks[i].gx, e->blocks[i].gy, e->blocks[i].mask);
    for (int i = 0; i < e->n_triggers; i++)
        fprintf(o, "REPLACE INTO triggers (gx, gy, kind, name) VALUES (%d, %d, '%s', '%s');\n",
                e->triggers[i].gx, e->triggers[i].gy, KIND_NAME[e->triggers[i].kind], e->triggers[i].name);
    for (int i = 0; i < e->n_objects; i++)
        fprintf(o, "INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('%s', %d, %d, %d, %d);\n",
                e->objects[i].name, e->objects[i].layer, e->objects[i].blocking, e->objects[i].gx, e->objects[i].gy);
    for (int i = 0; i < e->n_spawns; i++)
        fprintf(o, "INSERT INTO spawns (gx, gy, kind, count, level, respawn_s) VALUES (%d, %d, '%s', %d, %d, %d);\n",
                e->spawns[i].gx, e->spawns[i].gy, e->spawns[i].kind, e->spawns[i].count, e->spawns[i].level, e->spawns[i].respawn_s);
    for (int i = 0; i < e->n_gardens; i++)
        fprintf(o, "REPLACE INTO garden_cells (gx, gy, owner_id) VALUES (%d, %d, %d);\n",
                e->gardens[i].gx, e->gardens[i].gy, e->gardens[i].owner);
    for (int i = 0; i < e->n_resources; i++)
        fprintf(o, "INSERT INTO resources (gx, gy, kind, planted, respawn_s) VALUES (%d, %d, '%s', UNIX_TIMESTAMP() - %d * 60, %d) "
                   "ON DUPLICATE KEY UPDATE kind=VALUES(kind), planted=VALUES(planted), respawn_s=VALUES(respawn_s);\n",
                e->resources[i].gx, e->resources[i].gy, e->resources[i].kind, e->resources[i].age, e->resources[i].respawn_s);
    for (int i = 0; i < e->n_scatters; i++) {
        const ev_scatter *sc = &e->scatters[i];
        for (int y = 0; y < LG_MAP_H; y++)
            for (int x = 0; x < LG_MAP_W; x++) {
                int gx = sc->mx * LG_MAP_W + x, gy = sc->my * LG_MAP_H + y;
                unsigned h = cell_hash(gx, gy, sc->kind);
                if (h % 100u >= (unsigned)sc->percent || cell_used(e, gx, gy)) continue;
                int age = sc->kind[0] == 'r' ? 0 : (int)((h >> 8) % 40u);        /* alberi giovani fra 0 e 39 anni */
                fprintf(o, "INSERT IGNORE INTO resources (gx, gy, kind, planted, respawn_s) "
                           "VALUES (%d, %d, '%s', UNIX_TIMESTAMP() - %d * 60, %d);\n", gx, gy, sc->kind, age, sc->respawn_s);
            }
    }
    for (int i = 0; i < e->n_props; i++)
        fprintf(o, "INSERT INTO properties (id, name, owner_id) VALUES (%d, '%s', "
                   "COALESCE((SELECT id FROM characters WHERE name='%s'), 0)) "
                   "ON DUPLICATE KEY UPDATE name=VALUES(name), owner_id=VALUES(owner_id);\n",
                e->props[i].id, e->props[i].name, e->props[i].owner);
    for (int i = 0; i < e->n_doors; i++)
        fprintf(o, "REPLACE INTO property_cells (gx, gy, property_id) VALUES (%d, %d, %d);\n",
                e->doors[i].gx, e->doors[i].gy, e->doors[i].prop);
    for (int i = 0; i < e->n_safezones; i++)
        fprintf(o, "INSERT INTO safe_zones (x1, y1, x2, y2, name) VALUES (%d, %d, %d, %d, '%s');\n",
                e->safezones[i].x1, e->safezones[i].y1, e->safezones[i].x2, e->safezones[i].y2, e->safezones[i].name);
}

int ev_safezone_add(evfile *e, int ax, int ay, int bx, int by, const char *name)
{
    if (e->n_safezones >= 64 || !valid_ident(name)) return -1;
    ev_safezone *z = &e->safezones[e->n_safezones++];
    z->x1 = ax < bx ? ax : bx; z->x2 = ax < bx ? bx : ax;
    z->y1 = ay < by ? ay : by; z->y2 = ay < by ? by : ay;
    snprintf(z->name, sizeof z->name, "%.23s", name);
    return 0;
}

int ev_safezone_remove_at(evfile *e, int gx, int gy)
{
    int n = 0;
    for (int i = 0; i < e->n_safezones; ) {
        const ev_safezone *z = &e->safezones[i];
        if (gx >= z->x1 && gx <= z->x2 && gy >= z->y1 && gy <= z->y2) {
            e->safezones[i] = e->safezones[--e->n_safezones];
            n++;
        } else i++;
    }
    return n;
}
