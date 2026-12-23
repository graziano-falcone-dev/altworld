#include "logic.h"

#include <stdlib.h>
#include <string.h>

#define NMAPS (LG_WORLD_MAX * LG_WORLD_MAX)

typedef struct {
    int      slot[LG_LAYERS][LG_SLOTS];   /* id oggetto, 0 = libero */
    uint8_t  block_mask;
    char     trig[LG_EV_COUNT][LG_NAME_MAX];
} cell;

typedef struct {
    int  used;
    int  layer, blocking;
    int  placed, gx, gy;
    char name[LG_NAME_MAX];
} object;

struct lworld {
    int          w, h;
    cell        *maps[NMAPS];      /* LG_MAP_W*LG_MAP_H celle, allocate a richiesta */
    object      *obj;
    int          nobj, cap;
    lg_event_fn  handler;
    void        *hctx;
    int          depth;       /* annidamento eventi (teletrasporti a catena) */
};

int lg_in_world(const lworld *lw, int gx, int gy)
{
    return gx >= 0 && gy >= 0 && gx < lw->w * LG_MAP_W && gy < lw->h * LG_MAP_H;
}

static cell *cell_at(lworld *lw, int gx, int gy, int create)
{
    if (!lg_in_world(lw, gx, gy)) return NULL;
    int mx = gx / LG_MAP_W, my = gy / LG_MAP_H;
    cell **m = &lw->maps[my * LG_WORLD_MAX + mx];
    if (!*m) {
        if (!create) return NULL;
        *m = calloc((size_t)LG_MAP_W * LG_MAP_H, sizeof(cell));
        if (!*m) return NULL;
    }
    return &(*m)[(gy % LG_MAP_H) * LG_MAP_W + gx % LG_MAP_W];
}

lworld *lg_create(int w, int h)
{
    if (w < 1 || h < 1 || w > LG_WORLD_MAX || h > LG_WORLD_MAX) return NULL;
    lworld *lw = calloc(1, sizeof *lw);
    if (lw) { lw->w = w; lw->h = h; }
    return lw;
}

void lg_destroy(lworld *lw)
{
    if (!lw) return;
    for (int i = 0; i < NMAPS; i++) free(lw->maps[i]);
    free(lw->obj);
    free(lw);
}

void lg_set_event_handler(lworld *lw, lg_event_fn fn, void *ctx) { lw->handler = fn; lw->hctx = ctx; }

void lg_set_block(lworld *lw, int gx, int gy, uint8_t mask)
{
    cell *c = cell_at(lw, gx, gy, 1);
    if (c) c->block_mask = mask;
}

void lg_set_trigger(lworld *lw, int gx, int gy, lg_event_kind kind, const char *name)
{
    cell *c = cell_at(lw, gx, gy, 1);
    if (!c || kind < 0 || kind >= LG_EV_COUNT) return;
    strncpy(c->trig[kind], name ? name : "", LG_NAME_MAX - 1);
    c->trig[kind][LG_NAME_MAX - 1] = 0;
}

/* ---- oggetti (id da 1) ---- */
static object *getobj(const lworld *lw, int id)
{
    if (id < 1 || id > lw->nobj || !lw->obj[id - 1].used) return NULL;
    return &lw->obj[id - 1];
}

int lg_obj_create(lworld *lw, int layer, int blocking, const char *name)
{
    if (layer < 0 || layer >= LG_LAYERS) return 0;
    int i;
    for (i = 0; i < lw->nobj; i++) if (!lw->obj[i].used) break;
    if (i == lw->nobj) {
        if (lw->nobj == lw->cap) {
            int nc = lw->cap ? lw->cap * 2 : 64;
            object *n = realloc(lw->obj, (size_t)nc * sizeof *n);
            if (!n) return 0;
            lw->obj = n; lw->cap = nc;
        }
        lw->nobj++;
    }
    object *o = &lw->obj[i];
    memset(o, 0, sizeof *o);
    o->used = 1; o->layer = layer; o->blocking = blocking;
    if (name) { strncpy(o->name, name, LG_NAME_MAX - 1); }
    return i + 1;
}

void lg_obj_remove(lworld *lw, int id)
{
    object *o = getobj(lw, id);
    if (!o || !o->placed) return;
    cell *c = cell_at(lw, o->gx, o->gy, 0);
    if (c)
        for (int s = 0; s < LG_SLOTS; s++)
            if (c->slot[o->layer][s] == id) { c->slot[o->layer][s] = 0; break; }
    o->placed = 0;
}

void lg_obj_destroy(lworld *lw, int id)
{
    object *o = getobj(lw, id);
    if (!o) return;
    lg_obj_remove(lw, id);
    o->used = 0;
}

static int free_slot(cell *c, int layer)
{
    for (int s = 0; s < LG_SLOTS; s++) if (!c->slot[layer][s]) return s;
    return -1;
}

int lg_obj_place(lworld *lw, int id, int gx, int gy, int *ogx, int *ogy)
{
    object *o = getobj(lw, id);
    if (!o) return -1;
    lg_obj_remove(lw, id);
    /* anelli di raggio crescente (distanza di Manhattan) intorno al riquadro richiesto */
    for (int r = 0; r <= LG_OVERFLOW_RADIUS; r++)
        for (int dy = -r; dy <= r; dy++) {
            int rem = r - (dy < 0 ? -dy : dy);
            for (int k = 0; k < (rem ? 2 : 1); k++) {
                int dx = k ? rem : -rem;
                int x = gx + dx, y = gy + dy;
                cell *c = cell_at(lw, x, y, 1);
                if (!c) continue;
                if (o->blocking && (c->block_mask & (1u << o->layer))) continue;
                int s = free_slot(c, o->layer);
                if (s < 0) continue;
                c->slot[o->layer][s] = id;
                o->placed = 1; o->gx = x; o->gy = y;
                if (ogx) *ogx = x;
                if (ogy) *ogy = y;
                return 0;
            }
        }
    return -1;
}

int lg_obj_pos(const lworld *lw, int id, int *gx, int *gy)
{
    object *o = getobj(lw, id);
    if (!o || !o->placed) return -1;
    if (gx) *gx = o->gx;
    if (gy) *gy = o->gy;
    return 0;
}

void lg_obj_set_blocking(lworld *lw, int id, int b) { object *o = getobj(lw, id); if (o) o->blocking = b; }
int  lg_obj_blocking(const lworld *lw, int id)       { object *o = getobj(lw, id); return o ? o->blocking : 0; }
int  lg_obj_layer(const lworld *lw, int id)          { object *o = getobj(lw, id); return o ? o->layer : -1; }
const char *lg_obj_name(const lworld *lw, int id)    { object *o = getobj(lw, id); return o ? o->name : ""; }

int lg_obj_max(const lworld *lw) { return lw->nobj; }

int lg_find_obj(const lworld *lw, const char *name)
{
    for (int i = 0; i < lw->nobj; i++)
        if (lw->obj[i].used && strcmp(lw->obj[i].name, name) == 0) return i + 1;
    return 0;
}

int lg_first_obj_at(const lworld *lw, int gx, int gy)
{
    cell *c = cell_at((lworld *)lw, gx, gy, 0);
    if (!c) return 0;
    for (int l = 0; l < LG_LAYERS; l++)
        for (int s = 0; s < LG_SLOTS; s++)
            if (c->slot[l][s]) return c->slot[l][s];
    return 0;
}

int lg_near_named(const lworld *lw, int id, const char *name)
{
    object *me = getobj(lw, id);
    if (!me || !me->placed) return 0;
    for (int i = 0; i < lw->nobj; i++) {
        const object *o = &lw->obj[i];
        if (!o->used || !o->placed || strcmp(o->name, name) != 0) continue;
        int d = abs(o->gx - me->gx) + abs(o->gy - me->gy);
        if (d <= 1) return 1;
    }
    return 0;
}

int lg_slots_used(const lworld *lw, int gx, int gy, int layer)
{
    cell *c = cell_at((lworld *)lw, gx, gy, 0);
    int n = 0;
    if (!c || layer < 0 || layer >= LG_LAYERS) return 0;
    for (int s = 0; s < LG_SLOTS; s++) if (c->slot[layer][s]) n++;
    return n;
}

/* id dell'oggetto bloccante nel riquadro per quel livello, 0 se nessuno */
static int blocking_obj(const lworld *lw, cell *c, int layer, int ignore)
{
    for (int s = 0; s < LG_SLOTS; s++) {
        int id = c->slot[layer][s];
        if (id && id != ignore && lw->obj[id - 1].blocking) return id;
    }
    return 0;
}

int lg_blocked(const lworld *lw, int gx, int gy, int layer)
{
    if (!lg_in_world(lw, gx, gy)) return 1;
    cell *c = cell_at((lworld *)lw, gx, gy, 0);
    if (!c) return 0;
    return (c->block_mask & (1u << layer)) != 0 || blocking_obj(lw, c, layer, 0) != 0;
}

/* ---- eventi ---- */
static void fire(lworld *lw, lg_event_kind k, const char *name, int actor, int gx, int gy)
{
    if (!lw->handler || !name || !name[0]) return;
    if (lw->depth >= 8) return;
    lg_event ev = { k, name, actor, gx, gy };
    lw->depth++;
    lw->handler(lw->hctx, &ev);
    lw->depth--;
}

static void fire_cell(lworld *lw, lg_event_kind k, int actor, int gx, int gy)
{
    cell *c = cell_at(lw, gx, gy, 0);
    if (c) fire(lw, k, c->trig[k], actor, gx, gy);
}

/* oggetti con nome nel riquadro (porte, casse...): scatta anche il loro trigger */
static void fire_objects(lworld *lw, lg_event_kind k, int actor, int gx, int gy)
{
    cell *c = cell_at(lw, gx, gy, 0);
    if (!c) return;
    for (int l = 0; l < LG_LAYERS; l++)
        for (int s = 0; s < LG_SLOTS; s++) {
            int id = c->slot[l][s];
            if (id && id != actor && lw->obj[id - 1].name[0]) fire(lw, k, lw->obj[id - 1].name, actor, gx, gy);
        }
}

static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };

int lg_step(lworld *lw, int actor, lg_dir dir)
{
    object *o = getobj(lw, actor);
    if (!o || !o->placed || dir < 0 || dir > 3) return 0;
    int nx = o->gx + DX[dir], ny = o->gy + DY[dir];
    if (!lg_in_world(lw, nx, ny)) return 0;                 /* bordo del mondo: ci si ferma */

    cell *dst = cell_at(lw, nx, ny, 1);
    int blocked = (dst->block_mask & (1u << o->layer)) || blocking_obj(lw, dst, o->layer, actor);
    if (blocked) {
        fire_cell(lw, LG_EV_TOUCH, actor, nx, ny);
        fire_objects(lw, LG_EV_TOUCH, actor, nx, ny);
        return 0;
    }
    if (free_slot(dst, o->layer) < 0) return 0;             /* riquadro pieno: niente passo */

    lg_obj_remove(lw, actor);
    for (int s = 0; s < LG_SLOTS; s++)
        if (!dst->slot[o->layer][s]) { dst->slot[o->layer][s] = actor; break; }
    o->placed = 1; o->gx = nx; o->gy = ny;
    fire_cell(lw, LG_EV_STEP, actor, nx, ny);
    return 1;
}

void lg_action(lworld *lw, int actor, lg_dir dir)
{
    object *o = getobj(lw, actor);
    if (!o || !o->placed || dir < 0 || dir > 3) return;
    int nx = o->gx + DX[dir], ny = o->gy + DY[dir];
    fire_cell(lw, LG_EV_ACTION, actor, nx, ny);
    fire_objects(lw, LG_EV_ACTION, actor, nx, ny);
}

int lg_teleport(lworld *lw, int actor, int gx, int gy)
{
    int ax, ay;
    if (lg_obj_place(lw, actor, gx, gy, &ax, &ay) != 0) return -1;
    fire_cell(lw, LG_EV_STEP, actor, ax, ay);
    return 0;
}
