#define _POSIX_C_SOURCE 200809L
#include "wxfetch.h"
#include "server_priv.h"
#include "web.h"
#include "../rules/life.h"
#include "../rules/rules.h"
#include "../rules/npc.h"
#include "../common/auth.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void server_config_defaults(server_config *c)
{
    memset(c, 0, sizeof *c);
    c->port = 2912; c->world_w = 2; c->world_h = 1;
    c->spawn_x = 10; c->spawn_y = 12; c->tick_ms = 50; c->move_ticks = 3;
    c->agility_steps = 50; c->clock_s = 5;
    c->mob_vote_ms = 5000; c->mob_attack_pct = 100; c->inn_room_price = 5; c->inn_room_s = 3600; c->inn_rest_mult = 6; c->vote_window_ms = 1000; c->attack_ticks = 10;
    c->weather_random = 1; c->weather_change_s = 600;
    snprintf(c->weather_host, sizeof c->weather_host, "api.open-meteo.com");
    c->weather_port = 80; c->weather_refresh_s = 900;
    snprintf(c->weather_lat, sizeof c->weather_lat, "45.46");      /* Milano, finche' le mappe non hanno localita' */
    snprintf(c->weather_lon, sizeof c->weather_lon, "9.19");
    c->require_login = 1; c->reset_minutes = 15;
    c->hp_regen_permille = 5;
    c->stamina_base = 100; c->stamina_attack = 8; c->stamina_heavy = 6; c->stamina_regen = 4;
    c->stamina_run = 2; c->run_speed_pct = 160;
    c->hand_slots = 5; c->npc_day_s = 86400; c->npc_hour_s = 3600; c->strength_actions = 20; c->drop_expire_s = 86400; c->buff_time_pct = 100; c->combat_random = 1;
    c->price_mercenary = 50; c->price_slave = 100;
    snprintf(c->mail_cmd, sizeof c->mail_cmd, "mail");
    snprintf(c->mail_outbox, sizeof c->mail_outbox, "data/outbox");
    snprintf(c->web_bind, sizeof c->web_bind, "127.0.0.1");
    snprintf(c->script, sizeof c->script, "data/scripts/main.bas");
    snprintf(c->db_host, sizeof c->db_host, "127.0.0.1");
    snprintf(c->db_user, sizeof c->db_user, "altworld");
    snprintf(c->db_name, sizeof c->db_name, "altworld");
    c->db_port = 3306;
}

void server_config_from(server_config *c, const config *g)
{
    c->port = cfg_get_int(g, "port", c->port);
    c->world_w = cfg_get_int(g, "world_w", c->world_w);
    c->world_h = cfg_get_int(g, "world_h", c->world_h);
    c->spawn_x = cfg_get_int(g, "spawn_x", c->spawn_x);
    c->spawn_y = cfg_get_int(g, "spawn_y", c->spawn_y);
    c->tick_ms = cfg_get_int(g, "tick_ms", c->tick_ms);
    c->move_ticks = cfg_get_int(g, "move_ticks", c->move_ticks);
    c->db_port = cfg_get_int(g, "db_port", c->db_port);
    c->agility_steps = cfg_get_int(g, "agility_steps", c->agility_steps);
    c->clock_s = cfg_get_int(g, "clock_s", c->clock_s);
    c->weather_code = cfg_get_int(g, "weather_code", c->weather_code);
    c->climate_zone = cfg_get_int(g, "climate_zone", c->climate_zone);
    c->mail_command = strcmp(cfg_get(g, "mail_mode", c->mail_command ? "command" : "spool"), "command") == 0;
    c->web_port = cfg_get_int(g, "web_port", c->web_port);
    c->reset_minutes = cfg_get_int(g, "reset_minutes", c->reset_minutes);
    {
        const char *wm = cfg_get(g, "weather_mode", c->weather_http ? "open-meteo" : c->weather_random ? "random" : "fixed");
        c->weather_http = !strcmp(wm, "open-meteo") || !strcmp(wm, "http");
        c->weather_random = !c->weather_http && strcmp(wm, "fixed") != 0;
    }
    snprintf(c->weather_host, sizeof c->weather_host, "%s", cfg_get(g, "weather_host", c->weather_host));
    c->weather_port = cfg_get_int(g, "weather_port", c->weather_port);
    snprintf(c->weather_path, sizeof c->weather_path, "%s", cfg_get(g, "weather_path", c->weather_path));
    snprintf(c->weather_lat, sizeof c->weather_lat, "%s", cfg_get(g, "weather_lat", c->weather_lat));
    snprintf(c->weather_lon, sizeof c->weather_lon, "%s", cfg_get(g, "weather_lon", c->weather_lon));
    c->weather_refresh_s = cfg_get_int(g, "weather_refresh_s", c->weather_refresh_s);
    c->weather_change_s = cfg_get_int(g, "weather_change_s", c->weather_change_s);
    c->mob_vote_ms = cfg_get_int(g, "mob_vote_ms", c->mob_vote_ms);
    c->mob_attack_pct = cfg_get_int(g, "mob_attack_pct", c->mob_attack_pct);
    c->inn_room_price = cfg_get_int(g, "inn_room_price", c->inn_room_price);
    c->inn_room_s = cfg_get_int(g, "inn_room_s", c->inn_room_s);
    c->inn_rest_mult = cfg_get_int(g, "inn_rest_mult", c->inn_rest_mult);
    c->vote_window_ms = cfg_get_int(g, "vote_window_ms", c->vote_window_ms);
    c->attack_ticks = cfg_get_int(g, "attack_ticks", c->attack_ticks);
    c->player_hp = cfg_get_int(g, "player_hp", c->player_hp);
    c->incap_override_s = cfg_get_int(g, "incap_override_s", c->incap_override_s);
    c->hand_slots = cfg_get_int(g, "hand_slots", c->hand_slots);
    c->stamina_base = cfg_get_int(g, "stamina_base", c->stamina_base);
    c->stamina_attack = cfg_get_int(g, "stamina_attack", c->stamina_attack);
    c->stamina_heavy = cfg_get_int(g, "stamina_heavy", c->stamina_heavy);
    c->stamina_regen = cfg_get_int(g, "stamina_regen", c->stamina_regen);
    c->stamina_run = cfg_get_int(g, "stamina_run", c->stamina_run);
    c->run_speed_pct = cfg_get_int(g, "run_speed_pct", c->run_speed_pct);
    c->hp_regen_permille = cfg_get_int(g, "hp_regen_permille", c->hp_regen_permille);
    c->npc_day_s = cfg_get_int(g, "npc_day_s", c->npc_day_s);
    c->npc_hour_s = cfg_get_int(g, "npc_hour_s", c->npc_hour_s);
    c->strength_actions = cfg_get_int(g, "strength_actions", c->strength_actions);
    c->drop_expire_s = cfg_get_int(g, "drop_expire_s", c->drop_expire_s);
    c->buff_time_pct = cfg_get_int(g, "buff_time_pct", c->buff_time_pct);
    c->combat_random = cfg_get_int(g, "combat_random", c->combat_random);
    c->price_mercenary = cfg_get_int(g, "price_mercenary", c->price_mercenary);
    c->price_slave = cfg_get_int(g, "price_slave", c->price_slave);
#define STR(field, key) do { const char *v_ = cfg_get(g, key, NULL); if (v_) snprintf(c->field, sizeof c->field, "%s", v_); } while (0)
    STR(mail_cmd, "mail_command"); STR(mail_outbox, "mail_outbox"); STR(web_bind, "web_bind");
    STR(script, "script"); STR(db_host, "db_host"); STR(db_socket, "db_socket");
    STR(db_user, "db_user"); STR(db_pass, "db_pass"); STR(db_name, "db_name");
#undef STR
}

/* ---- invio ---- */
static void send_line(client_t *c, const char *fmt, ...) PLAT_PRINTF(2, 3);
static void send_line(client_t *c, const char *fmt, ...)
{
    char buf[LINE_MAX_LEN + 2];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, LINE_MAX_LEN, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= LINE_MAX_LEN) n = LINE_MAX_LEN - 1;
    if (c->web) {                                   /* sessione web: si conservano solo i messaggi utili */
        if (!strncmp(buf, "EV ", 3) || !strncmp(buf, "ERR", 3) || !strncmp(buf, "STATE", 5) || !strncmp(buf, "OK ", 3)) {
            if (c->weblog_n == 6) { memmove(c->weblog[0], c->weblog[1], 5 * 96); c->weblog_n = 5; }
            snprintf(c->weblog[c->weblog_n++], 96, "%.95s", buf);
        }
        return;
    }
    buf[n++] = '\n';
    if (!c->sock || plat_tcp_send(c->sock, buf, (size_t)n) != 0) c->dead = 1;
}

static void broadcast(server *s, const client_t *except, const char *line)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (c->obj && c != except && !c->dead) send_line(c, "%s", line);
    }
}

/* ---- gestione client ---- */
client_t *srv_alloc_web_client(server *s)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (!c->sock && !c->web && !c->obj) {
            memset(c, 0, sizeof *c);
            c->web = 1;
            c->want_dir = -1;
            return c;
        }
    }
    return NULL;
}

int srv_mob_at(server *s, int gx, int gy, char *kind, size_t kn, double *hp);
static void npcs_unload(server *s, client_t *c);
static void heavy_action(server *s, client_t *c);
static double gear_refresh(server *s, client_t *c, int announce);

static void save_all(server *s, client_t *c)
{
    int gx, gy;
    if (!c->obj || !c->ch.id || lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return;
    c->ch.gx = gx; c->ch.gy = gy; c->ch.dir = c->dir;
    db_character_save(s->db, &c->ch);
    db_stats_save(s->db, c->ch.id, &c->st);
    db_skill_save(s->db, c->ch.id, "walk", c->walk_level, c->walk_points);
}

static void send_stats(client_t *c)
{
    send_line(c, "STATS %d %d %d %d %d %ld", c->st.strength, c->st.agility, c->st.dexterity,
              c->st.intellect, c->st.luck, c->st.steps);
}

void srv_drop_client(server *s, client_t *c)
{
    if (c->obj) {
        save_all(s, c);
        npcs_unload(s, c);
        char line[48];
        snprintf(line, sizeof line, "DEL %d", c->obj);
        lg_obj_destroy(s->lw, c->obj);
        c->obj = 0;
        broadcast(s, c, line);
    }
    if (c->sock) plat_tcp_close(c->sock);
    memset(c, 0, sizeof *c);
}


/* ---- inventario e costruzione ---- */
typedef struct { server *s; client_t *c; } rowctx;

static void row_inv(void *x, const char *a, const char *b, const char *c, const char *d)
{ (void)c; (void)d; send_line(((rowctx *)x)->c, "INV %s %s", a, b); }

static void row_item(void *x, const char *a, const char *b, const char *c, const char *d)
{ send_line(((rowctx *)x)->c, "ITEM %s %s %s %s", a, b, c, d); }

static void row_gem(void *x, const char *a, const char *b, const char *c, const char *d)
{ (void)d; send_line(((rowctx *)x)->c, "GEM %s %s %s", a, b, c); }

/* Gemma composta: id, numero di pietre, nome (- se non e' una rosa), punti di stat (base + bonus). */
static void row_cgem(void *x, const char *a, const char *b, const char *c, const char *d)
{
    (void)d;
    const composite_gem *k = composite_for(atoi(b));
    send_line(((rowctx *)x)->c, "CGEM %s %s %s %d", a, b, c && c[0] ? c : "-", k ? k->stat_base + k->stat_bonus : 0);
}

/* Posti: le tasche (cfg.hand_slots) piu' le borse indossate, al massimo MAX_BAGS. Occupa un posto ogni pila
 * d'inventario (un tipo di materiale o di cibo, qualunque quantita') e ogni oggetto costruito non indossato;
 * monete e chiavi no. */
#define MAX_BAGS 2
static int item_capacity(server *s, client_t *c, int *bag_level)
{
    int lv[MAX_BAGS], nb = db_bags_equipped(s->db, c->ch.id, lv, MAX_BAGS), cap = s->cfg.hand_slots;
    for (int i = 0; i < nb; i++) cap += bag_slots(lv[i], 0);
    if (bag_level) *bag_level = nb ? lv[0] : 0;
    return cap;
}

static int slots_free(server *s, client_t *c) { return item_capacity(s, c, NULL) - db_slots_used(s->db, c->ch.id); }
static int free_item(const char *k) { return !strcmp(k, COIN_ITEM) || !strncmp(k, "key_", 4); }

/* C'e' posto per ricevere item, dopo aver tolto q1 di in1 e q2 di in2 (le pile che si svuotano liberano posto)? */
static int room_after(server *s, client_t *c, const char *item, const char *in1, long q1, const char *in2, long q2)
{
    if (free_item(item) || db_inv_get(s->db, c->ch.id, item) > 0) return 1;
    int freed = (in1 && !free_item(in1) && db_inv_get(s->db, c->ch.id, in1) == q1) +
                (in2 && !free_item(in2) && db_inv_get(s->db, c->ch.id, in2) == q2);
    return slots_free(s, c) + freed > 0;
}
static int room_for(server *s, client_t *c, const char *item) { return room_after(s, c, item, NULL, 0, NULL, 0); }

static void ground_announce(server *s, client_t *only, int gx, int gy, int count);

/* Da' una voce al giocatore; senza posto resta a terra ai suoi piedi (EV FULL). Ritorna 1 se e' in borsa. */
static int give_or_drop(server *s, client_t *c, const char *item, long qty)
{
    if (qty <= 0) return 0;
    if (room_for(s, c, item)) { db_inv_add(s->db, c->ch.id, item, qty); return 1; }
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) == 0 && db_ground_add(s->db, c->ch.id, gx, gy, item, qty, plat_time_unix()) == 0)
        ground_announce(s, NULL, gx, gy, db_ground_count(s->db, gx, gy));
    send_line(c, "EV FULL:%s:%ld", item, qty);
    return 0;
}

static void send_inventory(server *s, client_t *c)
{
    rowctx r = { s, c };
    db_inv_list(s->db, c->ch.id, row_inv, &r);
    db_items_list(s->db, c->ch.id, row_item, &r);
    db_item_gems_list(s->db, c->ch.id, row_gem, &r);
    db_composites_list(s->db, c->ch.id, row_cgem, &r);
    {
        db_item eq[EQ_COUNT + 2];
        int n = db_items_equipped(s->db, c->ch.id, eq, EQ_COUNT + 2);
        for (int i = 0; i < n; i++) send_line(c, "EQUIPPED %d", eq[i].id);
    }
    int bl, cap = item_capacity(s, c, &bl), lv[MAX_BAGS];
    send_line(c, "BAG %d %d %d %.1f %d %d", bl, db_slots_used(s->db, c->ch.id), cap,
              bag_weight_reduction_pct(bl), bag_stone_slots(bl), db_bags_equipped(s->db, c->ch.id, lv, MAX_BAGS));
    send_line(c, "INVEND");
}

static void ingot_key(char *buf, size_t n, material m) { snprintf(buf, n, "ingot_%s", material_name(m)); }

/* Carica nel formato delle regole i materiali che riguardano (kind, mat). */
static void load_inv(server *s, int char_id, item_kind k, material m, inventory *inv)
{
    char key[40];
    ingot_key(key, sizeof key, recipe_ingot_material(k, m));
    inv->ingots = (int)db_inv_get(s->db, char_id, key);
    inv->silver_ingots = (int)db_inv_get(s->db, char_id, "ingot_silver");
    inv->strips = (int)db_inv_get(s->db, char_id, "strips");
    inv->planks = (int)db_inv_get(s->db, char_id, "planks");
    inv->leather = (int)db_inv_get(s->db, char_id, "leather");
}

/* Scrive sul database la differenza fra l'inventario prima e dopo. */
static void store_inv(server *s, int char_id, item_kind k, material m, const inventory *before, const inventory *after)
{
    char key[40];
    ingot_key(key, sizeof key, recipe_ingot_material(k, m));
    long d;
    if ((d = after->ingots - before->ingots)) db_inv_add(s->db, char_id, key, d);
    if ((d = after->silver_ingots - before->silver_ingots)) db_inv_add(s->db, char_id, "ingot_silver", d);
    if ((d = after->strips - before->strips)) db_inv_add(s->db, char_id, "strips", d);
    if ((d = after->planks - before->planks)) db_inv_add(s->db, char_id, "planks", d);
    if ((d = after->leather - before->leather)) db_inv_add(s->db, char_id, "leather", d);
}

static void skill_use(server *s, client_t *c, const char *name)
{
    int lv; long pt;
    db_skill_load(s->db, c->ch.id, name, &lv, &pt);
    skill_add(&lv, &pt, 1);
    db_skill_save(s->db, c->ch.id, name, lv, pt);
    send_line(c, "SKILL %s %d %ld", name, lv, pt);
}

/* Animazione di lavoro vista da tutti: "WORKANIM obj tipo dir" (0 taglio, 1 scavo, 2 lavoro a mano). */
enum { WORK_CHOP = 0, WORK_DIG, WORK_HANDS };
static void broadcast_work(server *s, const client_t *c, int kind)
{
    char line[48];
    snprintf(line, sizeof line, "WORKANIM %d %d %d", c->obj, kind, c->dir);
    broadcast(s, NULL, line);
}

static void do_craft(server *s, client_t *c, const char *kname, const char *mname)
{
    int k = item_kind_parse(kname), m = material_parse(mname);
    recipe_cost cost;
    if (k < 0 || m < 0 || recipe_cost_for((item_kind)k, (material)m, &cost) != 0) { send_line(c, "ERR ricetta sconosciuta"); return; }
    if (!lg_near_named(s->lw, c->obj, "banco")) { send_line(c, "ERR serve il banco di lavoro"); return; }
    if (slots_free(s, c) <= 0) { send_line(c, "ERR borsa piena"); return; }
    inventory have;
    load_inv(s, c->ch.id, (item_kind)k, (material)m, &have);
    if (have.ingots < cost.ingots || have.silver_ingots < cost.silver_ingots || have.strips < cost.strips ||
        have.planks < cost.planks || have.leather < cost.leather) { send_line(c, "ERR materiali insufficienti"); return; }
    inventory after = have;
    after.ingots -= cost.ingots; after.silver_ingots -= cost.silver_ingots; after.strips -= cost.strips;
    after.planks -= cost.planks; after.leather -= cost.leather;
    store_inv(s, c->ch.id, (item_kind)k, (material)m, &have, &after);
    int id = db_item_create(s->db, c->ch.id, item_kind_name((item_kind)k), material_name((material)m), 1);
    if (id < 0) { send_line(c, "ERR database"); return; }
    skill_use(s, c, "craft");
    broadcast_work(s, c, WORK_HANDS);
    send_line(c, "OK CRAFT %d", id);
}

static void do_fuse(server *s, client_t *c, int ida, int idb)
{
    db_item a, b;
    if (ida == idb || db_item_get(s->db, c->ch.id, ida, &a) != 1 || db_item_get(s->db, c->ch.id, idb, &b) != 1) {
        send_line(c, "ERR oggetti non trovati"); return;
    }
    item ia = { (item_kind)item_kind_parse(a.kind), (material)material_parse(a.material), a.level };
    item ib = { (item_kind)item_kind_parse(b.kind), (material)material_parse(b.material), b.level };
    inventory have, work;
    load_inv(s, c->ch.id, ia.kind, ia.mat, &have);
    work = have;
    item out;
    fuse_result r = item_fuse(&ia, &ib, lg_near_named(s->lw, c->obj, "banco"), &work, &out);
    static const char *MSG[] = { "", "serve il banco di lavoro", "gli oggetti non sono gemelli",
                                 "livello massimo", "materiali insufficienti", "nessuna ricetta" };
    if (r != FUSE_OK) { send_line(c, "ERR %s", MSG[r]); return; }
    store_inv(s, c->ch.id, ia.kind, ia.mat, &have, &work);
    db_item_set_level(s->db, c->ch.id, ida, out.level);
    db_item_gems_move(s->db, c->ch.id, idb, ida, item_stone_slots(out.kind, out.mat, out.level));
    db_item_delete(s->db, c->ch.id, idb);
    gear_refresh(s, c, 1);
    skill_use(s, c, "craft");
    broadcast_work(s, c, WORK_HANDS);
    send_line(c, "OK FUSE %d %d", ida, out.level);
}

/* Statistiche con i buff attivi (cibo, pozioni). */
static stats eff_stats(const client_t *c)
{
    stats e = { c->st.strength, c->st.agility, c->st.dexterity, c->st.intellect, c->st.luck };
    int *f[BUFF_COUNT] = { &e.strength, &e.agility, &e.dexterity, &e.intellect, &e.luck };
    uint64_t now = plat_time_ms();
    for (int i = 0; i < 6; i++)
        if (c->buff[i].stat >= 0 && c->buff[i].stat < BUFF_COUNT && c->buff[i].until_ms > now) *f[c->buff[i].stat] += c->buff[i].amount;
    return e;
}

/* ---- equipaggiamento ---- */
static double carry_capacity(client_t *c)
{
    derived_stats d;
    stats e = eff_stats(c);
    stats_derive(&e, 100.0, &d);
    return d.carry_capacity;
}

/* "GEARMAT obj m0 .. m7": materiale di ogni slot ("-" se vuoto), per l'aspetto dei pezzi negli altri client. */
static void gearmat_line(int obj, const signed char *mats, char *out, size_t n)
{
    int w = snprintf(out, n, "GEARMAT %d", obj);
    for (int i = 0; i < EQ_COUNT && w > 0 && (size_t)w < n; i++)
        w += snprintf(out + w, n - (size_t)w, " %s", mats[i] >= 0 ? material_name((material)mats[i]) : "-");
}

/* Ricalcola dal database maschera, arma e peso indossato; invia LOAD al giocatore. */
static double gear_refresh(server *s, client_t *c, int announce)
{
    db_item eq[EQ_COUNT + 2];
    int n = db_items_equipped(s->db, c->ch.id, eq, EQ_COUNT + 2);
    double w = 0, att = 0, def = 0, gpct[EQ_COUNT + 2];
    int mask = 0;
    signed char mats[EQ_COUNT];
    memset(mats, -1, sizeof mats);
    c->weapon_level = 0;
    int weapon = -1;
    for (int i = 0; i < n; i++) {
        int k = item_kind_parse(eq[i].kind), m = material_parse(eq[i].material);
        gpct[i] = 0;
        if (k < 0 || m < 0) continue;
        equip_slot sl = item_equip_slot((item_kind)k);
        if (sl == EQ_NONE) continue;
        mask |= 1 << sl;
        mats[sl] = (signed char)m;
        w += item_weight((item_kind)k, (material)m);
        if (sl == EQ_WEAPON) { c->weapon_level = eq[i].level; weapon = k; }
        /* gemme incastonate: percentuale sulle statistiche di questo oggetto */
        char g[16][32];
        int ng = db_item_gems_get(s->db, eq[i].id, g, 16);
        for (int j = 0; j < ng; j++) {
            const gem_info *gi = gem_find(g[j]);
            db_composite cg;
            int cid;
            if (gi) gpct[i] += gi->bonus_pct;
            else if (sscanf(g[j], "c%d", &cid) == 1 && db_composite_get(s->db, cid, &cg) == 1) gpct[i] += composite_bonus_pct(cg.gems);
        }
    }
    double surplus = strength_surplus_bonus_pct(eff_stats(c).strength, w);
    for (int i = 0; i < n; i++) {
        int k = item_kind_parse(eq[i].kind), m = material_parse(eq[i].material);
        if (k < 0 || m < 0) continue;
        double mult = item_stat_mult(gpct[i], surplus);
        att += item_attack((item_kind)k, eq[i].level) * mult;
        def += item_defense((item_kind)k, (material)m, eq[i].level) * mult;
    }
    c->attack = att;
    c->defense = def;
    double cap = carry_capacity(c);
    send_line(c, "LOAD %.1f %.1f %.1f", w, cap, surplus);
    send_line(c, "ARMS %.2f %.2f", att, def);
    if (announce && mask != c->gear_mask) {
        char line[48];
        snprintf(line, sizeof line, "GEAR %d %d", c->obj, mask);
        broadcast(s, NULL, line);
    }
    if (announce && (mask != c->gear_mask || memcmp(mats, c->gear_mat, sizeof mats))) {
        char line[256];
        gearmat_line(c->obj, mats, line, sizeof line);
        broadcast(s, NULL, line);
    }
    if (announce && weapon != c->weapon_kind) {
        char line[48];
        snprintf(line, sizeof line, "WEAPON %d %s", c->obj, weapon >= 0 ? item_kind_name((item_kind)weapon) : "-");
        broadcast(s, NULL, line);
    }
    c->weapon_kind = weapon;
    c->gear_mask = mask;
    memcpy(c->gear_mat, mats, sizeof mats);
    return w;
}

static void do_equip(server *s, client_t *c, int id, int on)
{
    db_item it;
    if (db_item_get(s->db, c->ch.id, id, &it) != 1) { send_line(c, "ERR oggetti non trovati"); return; }
    int k = item_kind_parse(it.kind), m = material_parse(it.material);
    equip_slot sl = k < 0 ? EQ_NONE : item_equip_slot((item_kind)k);
    if (k == IT_BAG) {                                     /* borse: fino a MAX_BAGS indossate, aggiungono posti */
        int lv[MAX_BAGS], nb = db_bags_equipped(s->db, c->ch.id, lv, MAX_BAGS), worn = 0;
        db_item all[EQ_COUNT + 2 + MAX_BAGS];
        int na = db_items_equipped(s->db, c->ch.id, all, EQ_COUNT + 2 + MAX_BAGS);
        for (int i = 0; i < na; i++) if (all[i].id == id) worn = 1;
        if (on) {
            if (worn) { send_line(c, "ERR gia' indossato"); return; }
            if (nb >= MAX_BAGS) { send_line(c, "ERR puoi indossare al massimo %d borse", MAX_BAGS); return; }
        } else {
            if (!worn) { send_line(c, "ERR non indossato"); return; }
            if (slots_free(s, c) - bag_slots(it.level, 0) - 1 < 0) { send_line(c, "ERR svuota prima la borsa"); return; }
        }
        db_item_set_equipped(s->db, c->ch.id, id, on);
        send_line(c, "OK %s %d", on ? "EQUIP" : "UNEQUIP", id);
        return;
    }
    if (sl == EQ_NONE || m < 0) { send_line(c, "ERR non si indossa"); return; }
    db_item eq[EQ_COUNT + 2 + MAX_BAGS];
    int n = db_items_equipped(s->db, c->ch.id, eq, EQ_COUNT + 2 + MAX_BAGS);
    if (!on) {
        int need = 1;                                      /* il pezzo torna in borsa (con la spada anche lo scudo) */
        if (sl == EQ_WEAPON)
            for (int i = 0; i < n; i++) if (!strcmp(eq[i].kind, "shield")) need++;
        if (slots_free(s, c) < need) { send_line(c, "ERR borsa piena"); return; }
        db_item_set_equipped(s->db, c->ch.id, id, 0);
        if (sl == EQ_WEAPON)                               /* senza arma lo scudo non si usa */
            for (int i = 0; i < n; i++) if (!strcmp(eq[i].kind, "shield")) db_item_set_equipped(s->db, c->ch.id, eq[i].id, 0);
        gear_refresh(s, c, 1);
        send_line(c, "OK UNEQUIP %d", id);
        return;
    }
    double w = item_weight((item_kind)k, (material)m);
    int weapon = -1, replaced = 0, shield = 0;             /* shield: scudo da togliere (ascia e mazza a due mani) */
    for (int i = 0; i < n; i++) {
        int ki = item_kind_parse(eq[i].kind), mi = material_parse(eq[i].material);
        if (ki < 0 || mi < 0) continue;
        if (item_equip_slot((item_kind)ki) == EQ_WEAPON) weapon = ki;
        if (eq[i].id == id) { send_line(c, "ERR gia' indossato"); return; }
        if (item_equip_slot((item_kind)ki) == sl) replaced = eq[i].id;
        else if (ki == IT_SHIELD && sl == EQ_WEAPON && !shield_allowed_with((item_kind)k)) shield = eq[i].id;
        else w += item_weight((item_kind)ki, (material)mi);
    }
    if (sl == EQ_SHIELD && (weapon < 0 || !shield_allowed_with((item_kind)weapon))) {
        send_line(c, "ERR lo scudo richiede una spada a una mano, un pugnale o una lancia"); return;
    }
    if (w > carry_capacity(c)) { send_line(c, "ERR troppo pesante"); return; }
    /* il pezzo indossato libera il suo posto; con arma sostituita e scudo tolto ne servono due */
    if (shield && replaced && slots_free(s, c) < 1) { send_line(c, "ERR borsa piena"); return; }
    if (shield) db_item_set_equipped(s->db, c->ch.id, shield, 0);
    if (replaced) db_item_set_equipped(s->db, c->ch.id, replaced, 0);
    db_item_set_equipped(s->db, c->ch.id, id, 1);
    gear_refresh(s, c, 1);
    send_line(c, "OK EQUIP %d %s", id, equip_slot_name(sl));
}

/* Lavorazione di una gemma grezza al banco: rawgem_<nome> -> gem_<nome>, abilita' "jeweler".
 * Le gemme rare si tagliano solo da una non comune di grossa taglia (rawgem_big_<sorgente>). */
static void do_cutgem(server *s, client_t *c, const char *name)
{
    char raw[48], cut[40];
    const gem_info *g = gem_find(name);
    if (!g) { send_line(c, "ERR gemma sconosciuta"); return; }
    if (!lg_near_named(s->lw, c->obj, "banco")) { send_line(c, "ERR serve il banco di lavoro"); return; }
    if (g->rarity == GEM_RARE) snprintf(raw, sizeof raw, "rawgem_big_%s", rare_gem_source(name));
    else snprintf(raw, sizeof raw, "rawgem_%s", name);
    snprintf(cut, sizeof cut, "gem_%s", name);
    if (db_inv_get(s->db, c->ch.id, raw) < 1) { send_line(c, "ERR nessuna gemma grezza"); return; }
    if (!room_after(s, c, cut, raw, 1, NULL, 0)) { send_line(c, "ERR borsa piena"); return; }
    if (db_inv_add(s->db, c->ch.id, raw, -1) != 0) { send_line(c, "ERR nessuna gemma grezza"); return; }
    db_inv_add(s->db, c->ch.id, cut, 1);
    skill_use(s, c, "jeweler");
    broadcast_work(s, c, WORK_HANDS);
    send_line(c, "OK CUTGEM %s", name);
}

/* Incastona una gemma lavorata nel primo slot libero di un oggetto, al banco di lavoro. */
static void do_socket(server *s, client_t *c, int id, const char *name)
{
    db_item it;
    db_composite cg;
    char cut[40];
    int cid = 0;
    if (!gem_find(name) && !(sscanf(name, "c%d", &cid) == 1 && cid > 0 && db_composite_get(s->db, cid, &cg) == 1)) {
        send_line(c, "ERR gemma sconosciuta"); return;
    }
    if (db_item_get(s->db, c->ch.id, id, &it) != 1) { send_line(c, "ERR oggetti non trovati"); return; }
    if (!lg_near_named(s->lw, c->obj, "banco")) { send_line(c, "ERR serve il banco di lavoro"); return; }
    int k = item_kind_parse(it.kind), m = material_parse(it.material);
    int slots = k < 0 || m < 0 ? 0 : item_stone_slots((item_kind)k, (material)m, it.level);
    int used = db_item_gem_count(s->db, id);
    if (used < 0 || used >= slots) { send_line(c, "ERR nessuno slot libero"); return; }
    snprintf(cut, sizeof cut, "gem_%s", name);
    if (db_inv_add(s->db, c->ch.id, cut, -1) != 0) { send_line(c, "ERR nessuna gemma lavorata"); return; }
    if (db_item_gem_add(s->db, id, name) != 0) { db_inv_add(s->db, c->ch.id, cut, 1); send_line(c, "ERR database"); return; }
    gear_refresh(s, c, 0);                              /* se l'oggetto e' indossato cambia attacco/difesa */
    send_line(c, "OK SOCKET %d %d", id, used + 1);
}

static int skill_level(server *s, client_t *c, const char *name);
static int name_ok(const char *n);

/* Gemma composta: gemme rare tagliate per combaciare, al banco, con il livello del gioielliere richiesto.
 * La rosa inedita chiede un nome (filtrato) al primo creatore; poi la stessa configurazione riceve quel nome. */
static void do_compose(server *s, client_t *c, char *list, const char *name)
{
    const char *gem[32];
    int n = 0;
    for (char *t = strtok(list, ","); t && n < 32; t = strtok(NULL, ",")) gem[n++] = t;
    char cfg[256];
    int r = composite_config(gem, n, cfg, sizeof cfg);
    if (r < 0) { send_line(c, "ERR servono gemme rare lavorate"); return; }
    const composite_gem *kind = composite_for(n);
    if (!kind) { send_line(c, "ERR nessuna gemma composta da %d pietre", n); return; }
    if (!lg_near_named(s->lw, c->obj, "banco")) { send_line(c, "ERR serve il banco di lavoro"); return; }
    if (skill_level(s, c, "jeweler") < kind->jeweler_level) {
        send_line(c, "ERR serve gioielliere livello %d", kind->jeweler_level); return;
    }
    /* quante ne servono di ciascuna: la configurazione e' ordinata, quindi i doppioni sono contigui */
    char need[32][24];
    int cnt[32], nk = 0;
    {
        char tmp[256];
        snprintf(tmp, sizeof tmp, "%s", cfg);
        for (char *t = strtok(tmp, ","); t; t = strtok(NULL, ",")) {
            if (nk && !strcmp(need[nk - 1], t)) { cnt[nk - 1]++; continue; }
            snprintf(need[nk], sizeof need[nk], "%s", t);
            cnt[nk++] = 1;
        }
    }
    for (int i = 0; i < nk; i++) {
        char key[40];
        snprintf(key, sizeof key, "gem_%.23s", need[i]);
        if (db_inv_get(s->db, c->ch.id, key) < cnt[i]) { send_line(c, "ERR gemme insufficienti (%s)", need[i]); return; }
    }
    db_composite cg;
    int found = db_composite_find(s->db, cfg, &cg);
    if (found < 0) { send_line(c, "ERR database"); return; }
    if (!found) {
        memset(&cg, 0, sizeof cg);
        snprintf(cg.config, sizeof cg.config, "%s", cfg);
        cg.gems = n;
        cg.creator_id = c->ch.id;
        if (kind->stat_bonus > 1) {                     /* la rosa: l'unica con un nome */
            if (!name || !name[0]) { send_line(c, "ERR rosa inedita: scegli un nome"); return; }
            if (!name_ok(name) || strlen(name) < 3 || name_offensive(name)) { send_line(c, "ERR nome non ammesso"); return; }
            if (db_composite_name_used(s->db, name) != 0) { send_line(c, "ERR nome gia' usato"); return; }
            snprintf(cg.name, sizeof cg.name, "%s", name);
        }
        if (db_composite_create(s->db, &cg) < 0) { send_line(c, "ERR database"); return; }
    }
    for (int i = 0; i < nk; i++) {
        char key[40];
        snprintf(key, sizeof key, "gem_%.23s", need[i]);
        db_inv_add(s->db, c->ch.id, key, -cnt[i]);
    }
    char key[40];
    snprintf(key, sizeof key, "gem_c%d", cg.id);
    db_inv_add(s->db, c->ch.id, key, 1);
    skill_use(s, c, "jeweler");
    send_line(c, "OK COMPOSE %d %d %s", cg.id, n, cg.name[0] ? cg.name : "-");
}

static void on_give(void *ctx, int actor, const char *item_name, long qty)
{
    server *s = ctx;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (c->obj && c->obj == actor && qty > 0) {
            if (give_or_drop(s, c, item_name, qty)) send_line(c, "EV GIVE:%s:%ld", item_name, qty);
            return;
        }
    }
}


/* ---- mob, combattimento, voto, inabilita' ---- */
static unsigned rnd(server *s) { s->rng = s->rng * 1664525u + 1013904223u; return s->rng >> 8; }

static int mob_at(server *s, int gx, int gy)
{
    for (int i = 0; i < MAX_MOBS; i++) {
        mob_t *m = &s->mob[i];
        int x, y;
        if (m->used && m->alive && lg_obj_pos(s->lw, m->obj, &x, &y) == 0 && x == gx && y == gy) return i;
    }
    return -1;
}

static void send_hp(client_t *c) { send_line(c, "HP %.0f %.0f", c->hp < 0 ? 0 : c->hp, c->maxhp); }
static void send_sta(client_t *c)
{
    c->sta_sent = (int)c->sta;
    send_line(c, "STA %d %.0f", c->sta_sent, c->stamax);
}

/* Stamina: 1 se non basta per l'azione (e lo dice al giocatore), altrimenti la spende. */
static int tired(client_t *c, int cost)
{
    if (cost <= 0 || c->stamax <= 0) return 0;
    if (c->sta < cost) { send_line(c, "ERR sei senza fiato: aspetta un momento"); return 1; }
    c->sta -= cost;
    send_sta(c);
    return 0;
}

int srv_mob_at(server *s, int gx, int gy, char *kind, size_t kn, double *hp)
{
    int i = mob_at(s, gx, gy);
    if (i < 0) return 0;
    snprintf(kind, kn, "%s", s->mob[i].kind);
    *hp = s->mob[i].hp;
    return 1;
}

static void mob_announce_add(server *s, mob_t *m)
{
    int x, y;
    if (lg_obj_pos(s->lw, m->obj, &x, &y) != 0) return;
    char line[96];
    snprintf(line, sizeof line, "ADD %d mob_%s %d %d %d", m->obj, m->kind, x, y, m->dir);
    m->sent_x = x; m->sent_y = y; m->sent_dir = m->dir;
    broadcast(s, NULL, line);
}

static void mob_spawn_one(server *s, int spawn_idx)
{
    const db_spawn *sp = &s->spawn[spawn_idx];
    for (int i = 0; i < MAX_MOBS; i++) {
        mob_t *m = &s->mob[i];
        if (m->used) continue;
        int obj = lg_obj_create(s->lw, 1, 1, "");
        if (!obj) return;
        memset(m, 0, sizeof *m);
        m->used = 1; m->obj = obj; m->spawn = spawn_idx; m->level = sp->level > 0 ? sp->level : 1;
        snprintf(m->kind, sizeof m->kind, "%.15s", sp->kind);
        m->maxhp = m->hp = (!strcmp(m->kind, "coniglio") ? 6.0 : 20.0) * m->level;
        m->home_x = sp->gx; m->home_y = sp->gy;
        m->dir = LG_DIR_DOWN;
        m->vote_cd = s->cfg.mob_vote_ms / (s->cfg.tick_ms > 0 ? s->cfg.tick_ms : 50);
        for (int k = 0; k < 32; k++) m->votes[k] = -1;
        if (lg_obj_place(s->lw, obj, sp->gx, sp->gy, NULL, NULL) != 0) { lg_obj_destroy(s->lw, obj); m->used = 0; return; }
        m->alive = 1;
        return;
    }
}

static void mob_kill(server *s, mob_t *m, client_t *killer)
{
    char line[48];
    snprintf(line, sizeof line, "DEL %d", m->obj);
    lg_obj_remove(s->lw, m->obj);
    m->alive = 0;
    m->vote_deadline_ms = 0;
    m->respawn_at_ms = plat_time_ms() + (uint64_t)s->spawn[m->spawn].respawn_s * 1000u;
    broadcast(s, NULL, line);
    if (killer) {
        if (give_or_drop(s, killer, "raw_hide", 1))            /* pelliccia grezza (tabella di drop: punto aperto) */
            send_line(killer, "EV DROP:raw_hide:1");
        int meat = !strcmp(m->kind, "orso") ? 2 : !strcmp(m->kind, "lupo") || !strcmp(m->kind, "coniglio") ? 1 : 0;   /* carne dalla selvaggina */
        if (meat) {
            if (give_or_drop(s, killer, "raw_meat", meat)) send_line(killer, "EV DROP:raw_meat:%d", meat);
        }
        int coins = mob_coin_drop(s->spawn[m->spawn].level);
        db_inv_add(s->db, killer->ch.id, COIN_ITEM, coins);
        send_line(killer, "EV DROP:%s:%d", COIN_ITEM, coins);
    }
}

static void ground_announce(server *s, client_t *only, int gx, int gy, int count)
{
    char line[64];
    snprintf(line, sizeof line, "GROUND %d %d %d", gx, gy, count);
    if (only) send_line(only, "%s", line);
    else broadcast(s, NULL, line);
}

/* Drop alla sconfitta: le materie prime (chiavi comprese) restano a terra dove cade il personaggio.
 * Gli oggetti costruiti restano addosso (punto aperto "Drop": equipaggiamento). */
static void player_drop(server *s, client_t *c)
{
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return;
    if (db_ground_drop_all(s->db, c->ch.id, gx, gy, plat_time_unix()) > 0) {
        ground_announce(s, NULL, gx, gy, db_ground_count(s->db, gx, gy));
        send_line(c, "EV LOST:%d:%d", gx, gy);
    }
}

/* PICKUP <dir>: raccoglie quello che sta a terra nel riquadro di fronte o in quello occupato. */
static void do_pickup(server *s, client_t *c, int dir)
{
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return;
    int tx[2] = { gx + DX[dir], gx }, ty[2] = { gy + DY[dir], gy };
    for (int i = 0; i < 2; i++) {
        if (db_ground_count(s->db, tx[i], ty[i]) <= 0) continue;
        int left = 0, room = slots_free(s, c);
        int n = db_ground_take_limited(s->db, c->ch.id, tx[i], ty[i], room > 0 ? room : 0, &left);
        if (n > 0 || left > 0) {
            ground_announce(s, NULL, tx[i], ty[i], db_ground_count(s->db, tx[i], ty[i]));
            if (n > 0) send_line(c, "OK PICKUP %d %d %d", tx[i], ty[i], n);
            if (left > 0) send_line(c, "ERR borsa piena: %d cose restano a terra", left);
            return;
        }
    }
    send_line(c, "ERR niente da raccogliere");
}

typedef struct { server *s; client_t *c; } groundctx;
static void row_ground(void *x, const char *a, const char *b, const char *c, const char *d)
{
    (void)d;
    groundctx *g = x;
    ground_announce(g->s, g->c, atoi(a), atoi(b), atoi(c));
}

static void player_incapacitate(server *s, client_t *c)
{
    player_drop(s, c);
    c->dot_kind = -1;
    c->dot_until_ms = 0;
    double days = s->cfg.incap_override_s > 0 ? s->cfg.incap_override_s / 86400.0 : incapacity_days(0.2);
    c->incap = 1;
    c->hp = 0;
    c->want_dir = -1;
    c->ch.incap_start = plat_time_unix();
    c->ch.incap_days = days;
    db_character_save(s->db, &c->ch);
    send_hp(c);
    send_line(c, "STATE incap %ld", (long)(days * 86400.0 + 0.5));
}

static void player_revive(client_t *c, double hp_frac)
{
    c->incap = 0;
    c->ch.incap_start = 0;
    c->ch.incap_days = 0;
    c->hp = c->maxhp * hp_frac;
    send_hp(c);
    send_line(c, "STATE alive");
}

/* Quattro numeri in [0,1) per combat_resolve; senza casualita' (prove): sempre a segno, niente parate ne' critici. */
static void combat_rolls(server *s, double r[4])
{
    for (int i = 0; i < 4; i++)
        r[i] = s->cfg.combat_random ? (double)(rnd(s) & 0xFFFFFF) / 16777216.0 : (i == 0 ? 0.0 : 0.999999);
}

/* Colpo del giocatore con l'arma impugnata: aumenta l'abilita' e ritorna l'esito (danno prima della difesa). */
static combat_result player_strike(server *s, client_t *c, int target_agility, const stats *def, int def_can_parry)
{
    const weapon_info *w = weapon_find(c->weapon_kind);
    const char *skill = w ? item_kind_name(w->kind) : "unarmed";      /* ogni arma ha la propria abilita' */
    int lv; long pt;
    db_skill_load(s->db, c->ch.id, skill, &lv, &pt);
    stats e = eff_stats(c);
    double r[4];
    combat_rolls(s, r);
    combat_result o = combat_resolve(item_weapon_class(c->weapon_kind), &e, lv, c->attack,
                                     target_agility, def, def_can_parry, r);
    /* critico in piu' dell'arma (pugnale) */
    if (w && w->crit_pct > 0 && o.hit && !o.crit && s->cfg.combat_random && (double)(rnd(s) % 1000) < w->crit_pct * 10.0) {
        o.crit = 1; o.damage *= 2.0;
    }
    skill_add(&lv, &pt, 1);
    db_skill_save(s->db, c->ch.id, skill, lv, pt);
    send_line(c, "SKILL %s %d %ld", skill, lv, pt);
    if (!o.hit) send_line(c, "EV MISS");
    else if (o.crit) send_line(c, "EV CRIT");
    return o;
}

/* Colpo visibile agli altri client (animazione d'attacco): "SWING oggetto direzione". */
static void broadcast_swing(server *s, const client_t *except, int obj, int dir)
{
    char line[48];
    snprintf(line, sizeof line, "SWING %d %d", obj, dir);
    broadcast(s, except, line);
}

static client_t *player_at(server *s, const client_t *except, int gx, int gy)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *o = &s->cl[i];
        int x, y;
        if (o != except && o->obj && !o->dead && lg_obj_pos(s->lw, o->obj, &x, &y) == 0 && x == gx && y == gy) return o;
    }
    return NULL;
}

/* Prima di un colpo: attesa e stamina secondo l'arma. 0 se non si puo' ancora colpire. */
static int strike_begin(server *s, client_t *c, int dir)
{
    const weapon_info *w = weapon_find(c->weapon_kind);
    if (c->attack_cd > 0) return 0;
    if (tired(c, (s->cfg.stamina_attack * (w ? w->stamina_pct : 100) + 50) / 100)) return 0;
    c->attack_cd = (s->cfg.attack_ticks * (w ? w->cadence_pct : 100) + 50) / 100;
    if (c->attack_cd < 1) c->attack_cd = 1;
    broadcast_swing(s, c, c->obj, dir);
    return 1;
}

/* Il giocatore colpisce il riquadro di fronte (con la lancia anche il secondo, se il primo e' libero). Ritorna 1 se c'era un mob. */
static int player_attack(server *s, client_t *c, int dir)
{
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    int mi = mob_at(s, gx + DX[dir], gy + DY[dir]);
    const weapon_info *w = weapon_find(c->weapon_kind);
    for (int r = 2; mi < 0 && w && r <= w->reach && !player_at(s, c, gx + DX[dir] * (r - 1), gy + DY[dir] * (r - 1)) &&
                    !lg_blocked(s->lw, gx + DX[dir] * (r - 1), gy + DY[dir] * (r - 1), 1); r++)
        mi = mob_at(s, gx + DX[dir] * r, gy + DY[dir] * r);
    if (mi < 0) return 0;
    if (!strike_begin(s, c, dir)) return 1;
    mob_t *m = &s->mob[mi];
    /* agilita' del mob: 5 x livello (PLACEHOLDER); i mob non parano */
    combat_result o = player_strike(s, c, 5 * m->level, NULL, 0);
    if (!o.hit) return 1;
    m->hp -= o.damage;
    send_line(c, "EV HIT:mob_%s:%.0f", m->kind, m->hp < 0 ? 0 : m->hp);
    if (m->hp <= 0) mob_kill(s, m, c);
    return 1;
}

/* Zona consacrata (chiese, templi, santuari, aree di riposo): niente PvP. */
static int in_safe_zone(server *s, int gx, int gy)
{
    for (int i = 0; i < s->nsafe; i++)
        if (gx >= s->safe[i].x1 && gx <= s->safe[i].x2 && gy >= s->safe[i].y1 && gy <= s->safe[i].y2) return 1;
    return 0;
}

static void send_mark(client_t *c)
{
    int64_t left = c->ch.mark_until - plat_time_unix();
    send_line(c, "STATE mark %lld", (long long)(left > 0 ? left : 0));
}

/* PvP: l'azione su un giocatore adiacente lo colpisce (sempre, tranne nelle zone consacrate). Se il bersaglio e'
 * gia' inabile, il colpo allunga l'inabilita' (fino a 5 giorni) e chi colpisce riceve altrettanti giorni di
 * marchio, cumulativi. Ritorna 1 se c'era un giocatore. */
static int player_pvp(server *s, client_t *c, int dir)
{
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    const weapon_info *w = weapon_find(c->weapon_kind);
    int r = 1;                                             /* la lancia arriva al secondo riquadro, se il primo e' libero */
    client_t *t = player_at(s, c, gx + DX[dir], gy + DY[dir]);
    while (!t && w && r < w->reach && !lg_blocked(s->lw, gx + DX[dir] * r, gy + DY[dir] * r, 1)) {
        r++;
        t = player_at(s, c, gx + DX[dir] * r, gy + DY[dir] * r);
    }
    if (!t) return 0;
    if (in_safe_zone(s, gx, gy) || in_safe_zone(s, gx + DX[dir] * r, gy + DY[dir] * r)) {
        send_line(c, "ERR zona consacrata: qui non si combatte");
        return 1;
    }
    if (!strike_begin(s, c, dir)) return 1;
    stats te = eff_stats(t);
    /* un inabile non schiva e non para */
    combat_result o = player_strike(s, c, t->incap ? 0 : te.agility, t->incap ? NULL : &te, t->weapon_level > 0);
    if (!o.hit) return 1;
    if (o.parried) send_line(t, "EV PARRY:%s", c->name);
    double dmg = armor_reduce(o.damage, weapon_defense_left(c->weapon_kind, t->defense));
    if (!t->incap) {
        t->hp -= dmg;
        t->hurt_ms = plat_time_ms();
        send_line(c, "EV PVPHIT:%s:%.0f", t->name, t->hp < 0 ? 0 : t->hp);
        send_line(t, "EV PVPHITBY:%s:%.2f", c->name, dmg);
        if (t->hp <= 0) player_incapacitate(s, t);
        else send_hp(t);
        return 1;
    }
    /* infierire: giorni aggiunti = danno / vita massima (PLACEHOLDER), tetto di 5 giorni */
    double before = t->ch.incap_days, after = before + dmg / (t->maxhp > 0 ? t->maxhp : 1);
    if (after > MAX_INCAPACITY_DAYS) after = MAX_INCAPACITY_DAYS;
    double inflicted = after - before;
    int64_t now = plat_time_unix();
    t->ch.incap_days = after;
    db_character_save(s->db, &t->ch);
    send_line(t, "STATE incap %ld", (long)(after * 86400.0 - (double)(now - t->ch.incap_start)));
    send_line(t, "EV TORMENT:%s:%.3f", c->name, inflicted);
    if (inflicted > 0) {
        mark_state m = { c->ch.mark_until > now ? (double)(c->ch.mark_until - now) / 86400.0 : 0 };
        mark_add(&m, inflicted);
        c->ch.mark_until = now + (int64_t)(m.mark_days * 86400.0 + 0.5);
        db_character_save(s->db, &c->ch);
        send_mark(c);
    }
    send_line(c, "EV PVPHIT:%s:0", t->name);
    return 1;
}

/* Soccorso: RESCUE dir su un giocatore inabile adiacente, consumando una benda. Ritorna 1 se gestita. */
static int player_rescue(server *s, client_t *c, int dir)
{
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *t = &s->cl[i];
        int x, y;
        if (!t->obj || !t->incap || t == c || lg_obj_pos(s->lw, t->obj, &x, &y) != 0) continue;
        if (x != gx + DX[dir] || y != gy + DY[dir]) continue;
        if (db_inv_add(s->db, c->ch.id, "bandage", -1) != 0) { send_line(c, "ERR serve una benda"); return 1; }
        player_revive(t, 0.25);
        send_line(c, "EV RESCUE:%s", t->name);
        return 1;
    }
    return 0;
}

static int player_dist(server *s, int obj, int gx, int gy)
{
    int x, y;
    if (lg_obj_pos(s->lw, obj, &x, &y) != 0) return 9999;
    return abs(x - gx) + abs(y - gy);
}

static void mob_step_toward(server *s, mob_t *m, int tx, int ty)
{
    int x, y;
    if (lg_obj_pos(s->lw, m->obj, &x, &y) != 0) return;
    int dx = tx - x, dy = ty - y;
    int hor = dx > 0 ? LG_DIR_RIGHT : LG_DIR_LEFT, ver = dy > 0 ? LG_DIR_DOWN : LG_DIR_UP;
    int first = abs(dx) >= abs(dy) ? hor : ver, second = abs(dx) >= abs(dy) ? ver : hor;
    m->dir = first;
    if (lg_step(s->lw, m->obj, (lg_dir)first)) return;
    if ((second == hor ? dx : dy) != 0 && lg_step(s->lw, m->obj, (lg_dir)second)) m->dir = second;   /* aggira l'ostacolo */
}

/* Carattere dei mob che attaccano: raggio di aggressione, passo d'inseguimento, cadenza dell'attacco normale e
 * danno per livello; il voto (mossa speciale) arriva ogni mob_vote_ms x vote_mult. Valori PLACEHOLDER: il
 * giocatore cammina a un passo ogni ~150 ms, corre a ~95 ms, quindi al lupo si sfugge solo correndo. */
typedef struct { const char *kind; int aggro, step_ms, hit_ms; double dmg; int vote_mult; } mob_kind;
static const mob_kind MOB_KINDS[] = {
    { "lupo",  6, 160, 1500, 2.5, 1 },
    { "ragno", 5, 220, 1800, 2.0, 1 },
    { "orso",  4, 260, 2600, 4.0, 2 },
    { NULL,    5, 240, 2000, 2.5, 1 },          /* altri */
};
static const mob_kind *mob_kind_of(const mob_t *m)
{
    int i = 0;
    while (MOB_KINDS[i].kind && strcmp(MOB_KINDS[i].kind, m->kind)) i++;
    return &MOB_KINDS[i];
}

static void mob_strike(server *s, mob_t *m, client_t *target, double dmg, int voters, int special);
static void rest_stop(client_t *c, const char *why);

/* Prede (coniglio): non attaccano e scappano da chi si avvicina. */
static int mob_passive(const mob_t *m) { return !strcmp(m->kind, "coniglio"); }

static void mob_flee(server *s, mob_t *m, int tx, int ty)
{
    int x, y;
    if (lg_obj_pos(s->lw, m->obj, &x, &y) != 0) return;
    int dx = x - tx, dy = y - ty;
    int first = abs(dx) >= abs(dy) ? (dx >= 0 ? LG_DIR_RIGHT : LG_DIR_LEFT) : (dy >= 0 ? LG_DIR_DOWN : LG_DIR_UP);
    int side1 = first <= LG_DIR_DOWN ? (dx >= 0 ? LG_DIR_RIGHT : LG_DIR_LEFT) : (dy >= 0 ? LG_DIR_DOWN : LG_DIR_UP);
    int side2 = first <= LG_DIR_DOWN ? (side1 == LG_DIR_RIGHT ? LG_DIR_LEFT : LG_DIR_RIGHT)
                                     : (side1 == LG_DIR_DOWN ? LG_DIR_UP : LG_DIR_DOWN);
    const int tries[3] = { first, side1, side2 };
    for (int i = 0; i < 3; i++) {              /* via dritta, poi di lato: un muro non lo blocca subito */
        m->dir = tries[i];
        if (lg_step(s->lw, m->obj, (lg_dir)tries[i])) return;
    }
}

static void mob_vote_resolve(server *s, mob_t *m)
{
    int vals[32], n = 0;
    for (int k = 0; k < 32; k++) if (m->votes[k] >= 0) vals[n++] = m->votes[k];
    vote_result r = vote_tally(vals, n);
    m->vote_deadline_ms = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) if (s->cl[i].pending_vote == m->obj) s->cl[i].pending_vote = 0;

    int mx, my;
    if (lg_obj_pos(s->lw, m->obj, &mx, &my) != 0) return;
    /* la mossa colpisce il giocatore vivo piu' vicino, se adiacente; i votanti danno +1% ciascuno al danno */
    client_t *target = NULL;
    int best = 9999;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (!c->obj || c->incap || c->dead) continue;
        int d = player_dist(s, c->obj, mx, my);
        if (d < best) { best = d; target = c; }
    }
    if (!target || best > 1) return;
    mob_strike(s, m, target, vote_damage(5.0 * m->level, r.voters), r.voters, 1);
}

/* Colpo di un mob al bersaglio adiacente: schivata e parata come per il giocatore; la mossa speciale (votata)
 * aggiunge l'effetto nel tempo del tipo di mob. */
static void mob_strike(server *s, mob_t *m, client_t *target, double dmg, int voters, int special)
{
    int mx, my;
    if (lg_obj_pos(s->lw, m->obj, &mx, &my) != 0) return;
    {
        int tx, ty;
        if (lg_obj_pos(s->lw, target->obj, &tx, &ty) == 0)
            broadcast_swing(s, NULL, m->obj, ty < my ? 0 : ty > my ? 1 : tx > mx ? 2 : 3);
    }
    /* il mob colpisce: a segno 75% + 0,5% x livello - 0,1% x agilita' del bersaglio; il giocatore con l'arma
     * puo' parare (meta' danno). Formule PLACEHOLDER come quelle del giocatore. */
    stats te = eff_stats(target);
    double rr[4];
    combat_rolls(s, rr);
    double hitp = 75.0 + 0.5 * m->level - 0.1 * te.agility;
    if (rr[0] * 100.0 >= (hitp < 5 ? 5 : hitp > 95 ? 95 : hitp)) { send_line(target, "EV DODGE:mob_%s", m->kind); return; }
    if (rr[1] * 100.0 < combat_parry_pct(&te, target->weapon_level > 0)) { dmg *= 0.5; send_line(target, "EV PARRY:mob_%s", m->kind); }
    dmg = armor_reduce(dmg, target->defense);
    target->hp -= dmg;
    target->hurt_ms = plat_time_ms();
    rest_stop(target, "hurt");
    send_line(target, "EV MOBHIT:mob_%s:%.2f:%d", m->kind, dmg, voters);
    if (target->hp <= 0) { player_incapacitate(s, target); return; }
    send_hp(target);
    double dps, base;
    int dk = mob_dot(m->kind, &dps, &base);
    if (special && dk >= 0) {                                 /* veleno, emorragia...: la durata la accorcia l'intelletto */
        double dur = dot_duration_s(base, eff_stats(target).intellect);
        uint64_t now = plat_time_ms();
        target->dot_kind = dk; target->dot_dps = dps;
        target->dot_until_ms = now + (uint64_t)(dur * 1000.0);
        target->dot_next_ms = now + 1000;
        send_line(target, "DOT %s %.1f", dot_name(dk), dur);
    }
}

static void mobs_tick(server *s)
{
    uint64_t now = plat_time_ms();
    int vote_ticks = s->cfg.mob_vote_ms / (s->cfg.tick_ms > 0 ? s->cfg.tick_ms : 50);
    if (vote_ticks < 1) vote_ticks = 1;

    for (int i = 0; i < MAX_MOBS; i++) {
        mob_t *m = &s->mob[i];
        if (!m->used) continue;
        if (!m->alive) {
            if (now >= m->respawn_at_ms) {
                m->hp = m->maxhp;
                if (lg_obj_place(s->lw, m->obj, m->home_x, m->home_y, NULL, NULL) == 0) {
                    m->alive = 1;
                    m->vote_cd = vote_ticks;
                    mob_announce_add(s, m);
                }
            }
            continue;
        }
        int mx, my;
        if (lg_obj_pos(s->lw, m->obj, &mx, &my) != 0) continue;

        /* bersaglio: il giocatore vivo piu' vicino entro il raggio del tipo, fuori dalle zone consacrate; oltre 12
         * riquadri da casa il mob lascia perdere e torna indietro */
        const mob_kind *mk = mob_kind_of(m);
        int leash = abs(mx - m->home_x) > 12 || abs(my - m->home_y) > 12;
        client_t *tgt = NULL;
        int best = (mob_passive(m) ? 5 : mk->aggro) + 1;
        for (int k = 0; k < MAX_CLIENTS; k++) {
            client_t *c = &s->cl[k];
            int px, py;
            if (!c->obj || c->incap || c->dead || lg_obj_pos(s->lw, c->obj, &px, &py) != 0) continue;
            if (!mob_passive(m) && (leash || in_safe_zone(s, px, py))) continue;
            int d = player_dist(s, c->obj, mx, my);
            if (d < best) { best = d; tgt = c; }
        }

        if (m->wander_cd > 0) m->wander_cd--;
        if (mob_passive(m)) {                  /* preda: scappa entro 3 riquadri, altrimenti bruca vicino a casa */
            if (m->wander_cd == 0) {
                if (tgt && best <= 3) {
                    int tx, ty;
                    lg_obj_pos(s->lw, tgt->obj, &tx, &ty);
                    mob_flee(s, m, tx, ty);
                    m->wander_cd = 3;          /* piu' veloce di chi cammina: va inseguita correndo */
                } else {
                    m->wander_cd = 8 + (int)(rnd(s) % 10);
                    int d = (int)(rnd(s) % 4);
                    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
                    int nx = mx + DX[d], ny = my + DY[d];
                    if (abs(nx - m->home_x) <= 4 && abs(ny - m->home_y) <= 4) { m->dir = d; lg_step(s->lw, m->obj, (lg_dir)d); }
                }
            }
            tgt = NULL;                         /* niente voto e niente attacco */
        } else if (tgt) {                       /* caccia: insegue al proprio passo e attacca da solo quando e' accanto */
            int tx, ty;
            lg_obj_pos(s->lw, tgt->obj, &tx, &ty);
            int pct = s->cfg.mob_attack_pct;
            if (best > 1) {
                if (now >= m->next_step_ms) { mob_step_toward(s, m, tx, ty); m->next_step_ms = now + (uint64_t)mk->step_ms; }
                if (pct > 0 && m->next_hit_ms < now + (uint64_t)(mk->hit_ms * pct / 200))
                    m->next_hit_ms = now + (uint64_t)(mk->hit_ms * pct / 200);   /* appena arriva: mezzo giro di attesa */
            } else {
                m->dir = ty < my ? LG_DIR_UP : ty > my ? LG_DIR_DOWN : tx > mx ? LG_DIR_RIGHT : LG_DIR_LEFT;
                if (pct > 0 && now >= m->next_hit_ms && !m->vote_deadline_ms) {
                    mob_strike(s, m, tgt, mk->dmg * m->level, 0, 0);
                    m->next_hit_ms = now + (uint64_t)(mk->hit_ms * pct / 100);
                }
            }
            m->wander_cd = 4;
        } else if (m->wander_cd == 0) {
            m->wander_cd = 6 + (int)(rnd(s) % 6);
            if (leash) mob_step_toward(s, m, m->home_x, m->home_y);
            else if (rnd(s) % 2) {
                int d = (int)(rnd(s) % 4);
                static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
                int nx = mx + DX[d], ny = my + DY[d];
                if (abs(nx - m->home_x) <= 3 && abs(ny - m->home_y) <= 3) { m->dir = d; lg_step(s->lw, m->obj, (lg_dir)d); }
            }
        }

        /* voto distribuito: il server decide quando, i client aggiungono un numero a 3 bit */
        if (m->vote_deadline_ms) {
            if (now >= m->vote_deadline_ms) mob_vote_resolve(s, m);
        } else if (tgt && --m->vote_cd <= 0) {
            m->vote_cd = vote_ticks * mk->vote_mult;
            m->vote_deadline_ms = now + (uint64_t)s->cfg.vote_window_ms;
            for (int k = 0; k < 32; k++) m->votes[k] = -1;
            for (int k = 0; k < MAX_CLIENTS; k++) {
                client_t *c = &s->cl[k];
                if (c->obj && !c->dead && player_dist(s, c->obj, mx, my) <= 8) {
                    c->pending_vote = m->obj;
                    send_line(c, "VOTE %d", m->obj);
                }
            }
        }

        /* posizione verso i client */
        int x, y;
        if (lg_obj_pos(s->lw, m->obj, &x, &y) == 0 && (x != m->sent_x || y != m->sent_y || m->dir != m->sent_dir)) {
            char line[64];
            snprintf(line, sizeof line, "POS %d %d %d %d", m->obj, x, y, m->dir);
            m->sent_x = x; m->sent_y = y; m->sent_dir = m->dir;
            broadcast(s, NULL, line);
        }
    }
}

/* ---- NPG del paese: locandiere, cameriera ---- */
/* Dagli oggetti "png_<tipo>" caricati con il mondo: l'oggetto segnaposto lascia il posto a un attore. La
 * cameriera si annota i tavoli ("tavolo") entro 8 riquadri e gira a servirli. */
static void folk_load(server *s)
{
    int max = lg_obj_max(s->lw), nf = 0;
    for (int id = 1; id <= max && nf < MAX_FOLK; id++) {
        const char *nm = lg_obj_name(s->lw, id);
        int x, y;
        if (strncmp(nm, "png_", 4) || lg_obj_pos(s->lw, id, &x, &y) != 0) continue;
        folk_t *f = &s->folk[nf];
        memset(f, 0, sizeof *f);
        snprintf(f->kind, sizeof f->kind, "%.15s", nm + 4);
        lg_obj_destroy(s->lw, id);
        f->obj = lg_obj_create(s->lw, 1, 1, f->kind);
        if (!f->obj || lg_obj_place(s->lw, f->obj, x, y, NULL, NULL) != 0) continue;
        f->used = 1; f->home_x = x; f->home_y = y; f->dir = LG_DIR_DOWN;
        f->sent_x = x; f->sent_y = y; f->sent_dir = f->dir;
        f->next_ms = plat_time_ms() + 2000;
        nf++;
    }
    for (int i = 0; i < nf; i++) {
        folk_t *f = &s->folk[i];
        if (strcmp(f->kind, "cameriera")) continue;          /* gli altri restano al loro posto */
        for (int id = 1; id <= max && f->ntables < 8; id++) {
            int x, y;
            if (strcmp(lg_obj_name(s->lw, id), "tavolo") || lg_obj_pos(s->lw, id, &x, &y) != 0) continue;
            if (abs(x - f->home_x) <= 8 && abs(y - f->home_y) <= 8) {
                f->tables[f->ntables][0] = x; f->tables[f->ntables][1] = y; f->ntables++;
            }
        }
    }
}

static folk_t *folk_at(server *s, int gx, int gy)
{
    for (int i = 0; i < MAX_FOLK; i++) {
        folk_t *f = &s->folk[i];
        int x, y;
        if (f->used && lg_obj_pos(s->lw, f->obj, &x, &y) == 0 && x == gx && y == gy) return f;
    }
    return NULL;
}

/* Un passo verso la meta (prima l'asse piu' lungo, poi l'altro); ritorna 1 se si e' mosso. */
static int folk_step(server *s, folk_t *f, int tx, int ty)
{
    int x, y;
    if (lg_obj_pos(s->lw, f->obj, &x, &y) != 0) return 0;
    int dx = tx - x, dy = ty - y;
    int hor = dx > 0 ? LG_DIR_RIGHT : LG_DIR_LEFT, ver = dy > 0 ? LG_DIR_DOWN : LG_DIR_UP;
    int a = abs(dx) >= abs(dy) ? hor : ver, b = abs(dx) >= abs(dy) ? ver : hor;
    if ((a == hor ? dx : dy) != 0 && lg_step(s->lw, f->obj, (lg_dir)a)) { f->dir = a; return 1; }
    if ((b == hor ? dx : dy) != 0 && lg_step(s->lw, f->obj, (lg_dir)b)) { f->dir = b; return 1; }
    return 0;
}

static void folk_tick(server *s)
{
    uint64_t now = plat_time_ms();
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    for (int i = 0; i < MAX_FOLK; i++) {
        folk_t *f = &s->folk[i];
        if (!f->used || now < f->next_ms) continue;
        int x, y;
        if (lg_obj_pos(s->lw, f->obj, &x, &y) != 0) continue;
        if (f->ntables == 0) {                               /* locandiere: resta al suo posto, si guarda intorno */
            if (x != f->home_x || y != f->home_y) folk_step(s, f, f->home_x, f->home_y);
            else f->dir = (rnd(s) % 3) ? LG_DIR_DOWN : (rnd(s) % 2 ? LG_DIR_LEFT : LG_DIR_RIGHT);
            f->next_ms = now + 3000 + rnd(s) % 4000;
        } else if (!f->has_goal) {                           /* cameriera: un tavolo a caso, ogni tanto il bancone */
            int k = (int)(rnd(s) % (unsigned)(f->ntables + 1));
            int tx = k < f->ntables ? f->tables[k][0] : f->home_x, ty = k < f->ntables ? f->tables[k][1] : f->home_y;
            if (k < f->ntables) {                            /* un lato libero del tavolo */
                int side = (int)(rnd(s) % 4);
                for (int t = 0; t < 4; t++) {
                    int d = (side + t) % 4, nx = tx + DX[d], ny = ty + DY[d];
                    if (!lg_blocked(s->lw, nx, ny, 1)) { tx = nx; ty = ny; break; }
                }
            }
            /* la meta e' dove si trova gia': ne sceglie subito un'altra, senza restare ferma a servire nessuno */
            f->goal_x = tx; f->goal_y = ty; f->has_goal = tx != x || ty != y; f->stuck = 0;
            f->next_ms = now + (f->has_goal ? 400 : 100);
        } else if (x == f->goal_x && y == f->goal_y) {       /* arrivata: si volta verso il tavolo e serve */
            for (int k = 0; k < f->ntables; k++)
                for (int d = 0; d < 4; d++)
                    if (x + DX[d] == f->tables[k][0] && y + DY[d] == f->tables[k][1]) f->dir = d;
            f->has_goal = 0;
            f->next_ms = now + 2500 + rnd(s) % 3500;
        } else {
            if (folk_step(s, f, f->goal_x, f->goal_y)) f->stuck = 0;
            else if (++f->stuck > 6) f->has_goal = 0;        /* strada chiusa (qualcuno in mezzo): altra meta */
            else {                                           /* di lato, per aggirare */
                int d = (int)(rnd(s) % 4);
                if (lg_step(s->lw, f->obj, (lg_dir)d)) f->dir = d;
            }
            f->next_ms = now + 420;
        }
        if (lg_obj_pos(s->lw, f->obj, &x, &y) == 0 && (x != f->sent_x || y != f->sent_y || f->dir != f->sent_dir)) {
            char line[64];
            snprintf(line, sizeof line, "POS %d %d %d %d", f->obj, x, y, f->dir);
            f->sent_x = x; f->sent_y = y; f->sent_dir = f->dir;
            broadcast(s, NULL, line);
        }
    }
}

/* Cibo della locanda (piatti gia' cotti) e prezzi: PLACEHOLDER. */
static const struct { const char *item, *label; int price; } INN_MENU[] = {
    { "zuppa", "zuppa calda", 3 }, { "polenta", "polenta", 2 }, { "carne_arrosto", "carne arrosto", 4 },
    { "stufato", "stufato", 5 },
};

static int near_folk(server *s, client_t *c, const char *kind, int range)
{
    int px, py;
    if (lg_obj_pos(s->lw, c->obj, &px, &py) != 0) return 0;
    for (int i = 0; i < MAX_FOLK; i++) {
        folk_t *f = &s->folk[i];
        int x, y;
        if (f->used && !strcmp(f->kind, kind) && lg_obj_pos(s->lw, f->obj, &x, &y) == 0 &&
            abs(x - px) + abs(y - py) <= range) return 1;
    }
    return 0;
}

/* Dialogo: TALK chi testo, poi le proposte OFFER comando|etichetta, chiuse da TALKEND (il client apre l'elenco). */
static void folk_talk(server *s, client_t *c, const char *kind)
{
    char b[48];
    if (c->ch.mark_until > plat_time_unix()) {
        send_line(c, "TALK %s Fuori di qui, marchiato: qui non serviamo quelli come te.", kind);
        send_line(c, "TALKEND");
        return;
    }
    if (!strcmp(kind, "locandiere")) {
        int64_t left = c->inn_until - plat_time_unix();
        if (left > 0) send_line(c, "TALK locandiere La tua stanza e' pronta, di sopra: riposa quanto vuoi.");
        else send_line(c, "TALK locandiere Benvenuto alla locanda! Un letto caldo e un piatto per la strada?");
        snprintf(b, sizeof b, "una stanza (%d monete)", s->cfg.inn_room_price);
        if (left <= 0) send_line(c, "OFFER INN room|%s", b);
        for (size_t i = 0; i < sizeof INN_MENU / sizeof INN_MENU[0]; i++)
            send_line(c, "OFFER INN buy %s|%s (%d)", INN_MENU[i].item, INN_MENU[i].label, INN_MENU[i].price);
    } else if (!strcmp(kind, "cameriera")) {
        static const char *HELLO[] = { "Siediti pure, arrivo subito!", "Oggi lo stufato e' buono, fidati.",
                                       "Le camere? Chiedi al locandiere, al bancone." };
        send_line(c, "TALK cameriera %s", HELLO[rnd(s) % 3]);
        for (size_t i = 0; i < sizeof INN_MENU / sizeof INN_MENU[0]; i++)
            send_line(c, "OFFER INN buy %s|%s (%d)", INN_MENU[i].item, INN_MENU[i].label, INN_MENU[i].price);
    } else send_line(c, "TALK %s Buona giornata.", kind);
    send_line(c, "OFFER #CLOSE|niente, grazie");
    send_line(c, "TALKEND");
}

/* INN room | INN buy piatto: accanto al bancone ("taverna") o vicino al locandiere o alla cameriera. */
static void do_inn(server *s, client_t *c, const char *what, const char *item)
{
    if (!lg_near_named(s->lw, c->obj, "taverna") && !near_folk(s, c, "locandiere", 2) && !near_folk(s, c, "cameriera", 2)) {
        send_line(c, "ERR serve il locandiere o la cameriera"); return;
    }
    if (c->ch.mark_until > plat_time_unix()) { send_line(c, "ERR sei marchiato: nessuno ti vende o ti serve"); return; }
    if (!strcmp(what, "room")) {
        int64_t now = plat_time_unix();
        if (c->inn_until > now) { send_line(c, "ERR hai gia' una stanza"); return; }
        if (db_inv_add(s->db, c->ch.id, COIN_ITEM, -(long)s->cfg.inn_room_price) != 0) {
            send_line(c, "ERR servono %d monete", s->cfg.inn_room_price); return;
        }
        c->inn_until = now + s->cfg.inn_room_s;
        send_line(c, "EV INN:room:%d", s->cfg.inn_room_s);
        send_line(c, "OK INN room %ld", db_inv_get(s->db, c->ch.id, COIN_ITEM));
        return;
    }
    for (size_t i = 0; i < sizeof INN_MENU / sizeof INN_MENU[0]; i++) {
        if (strcmp(INN_MENU[i].item, item)) continue;
        if (!room_for(s, c, item)) { send_line(c, "ERR borsa piena"); return; }
        if (db_inv_add(s->db, c->ch.id, COIN_ITEM, -(long)INN_MENU[i].price) != 0) {
            send_line(c, "ERR servono %d monete", INN_MENU[i].price); return;
        }
        db_inv_add(s->db, c->ch.id, item, 1);
        send_line(c, "OK INN buy %s %ld", item, db_inv_get(s->db, c->ch.id, COIN_ITEM));
        return;
    }
    send_line(c, "ERR non lo serviamo");
}

static void rest_stop(client_t *c, const char *why)
{
    if (!c->resting) return;
    c->resting = 0;
    send_line(c, "STATE rest 0");
    send_line(c, "EV REST:%s", why);
}

/* ACTION verso un NPG del paese, il bancone della locanda o un letto. Ritorna 1 se gestita. */
static int player_talk(server *s, client_t *c, int dir)
{
    static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    int tx = gx + DX[dir], ty = gy + DY[dir];
    folk_t *f = folk_at(s, tx, ty);
    if (f) {
        f->dir = dir == LG_DIR_UP ? LG_DIR_DOWN : dir == LG_DIR_DOWN ? LG_DIR_UP : dir == LG_DIR_LEFT ? LG_DIR_RIGHT : LG_DIR_LEFT;
        f->next_ms = plat_time_ms() + 6000;                  /* si ferma ad ascoltare */
        folk_talk(s, c, f->kind);
        return 1;
    }
    int o = lg_first_obj_at(s->lw, tx, ty);
    const char *nm = o ? lg_obj_name(s->lw, o) : "";
    if (!strcmp(nm, "taverna")) { folk_talk(s, c, "locandiere"); return 1; }
    if (!strcmp(nm, "letto")) {
        if (c->inn_until <= plat_time_unix()) { send_line(c, "ERR il letto e' della locanda: chiedi una stanza al locandiere"); return 1; }
        if (c->resting) { rest_stop(c, "up"); return 1; }
        c->resting = 1;
        send_line(c, "STATE rest 1");
        send_line(c, "EV REST:start");
        return 1;
    }
    return 0;
}

static void incap_tick(server *s)
{
    int64_t now = plat_time_unix();
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (!c->obj || !c->incap) continue;
        life_state st = life_state_at(c->ch.incap_start, c->ch.incap_days, now, 0);
        if (st == ALIVE) player_revive(c, 0.5);
        else if (st == DEAD_FOR_GOOD) {              /* oltre 5 giorni: morte definitiva */
            send_line(c, "STATE dead");
            db_character_wipe(s->db, c->ch.id);
            c->ch.id = 0;
            c->dead = 1;
        }
    }
}


/* ---- agricoltura: semina, raccolta, estrattore di semi ---- */
static const int DXS[4] = { 0, 0, 1, -1 }, DYS[4] = { -1, 1, 0, 0 };

static plant_t *plant_at(server *s, int gx, int gy)
{
    for (int i = 0; i < MAX_PLANTS; i++)
        if (s->plant[i].used && s->plant[i].d.gx == gx && s->plant[i].d.gy == gy) return &s->plant[i];
    return NULL;
}

static void plant_send(server *s, client_t *only, const plant_t *p)
{
    char line[96];
    snprintf(line, sizeof line, "PLANT %d %d %s %d", p->d.gx, p->d.gy, p->d.species, p->stage);
    if (only) send_line(only, "%s", line);
    else broadcast(s, NULL, line);
}

static plant_t *plant_add(server *s, const db_plant *d)
{
    const plant_species *sp = plant_find(d->species);
    if (!sp) return NULL;
    for (int i = 0; i < MAX_PLANTS; i++) {
        plant_t *p = &s->plant[i];
        if (p->used) continue;
        p->used = 1; p->d = *d; p->sp = sp;
        p->stage = (int)plant_stage_at(sp, d->sown, plat_time_unix());
        return p;
    }
    return NULL;
}

/* Ricalcola gli stadi: invia i cambi, toglie le piante morte (le annuali spariscono dopo un anno). */
static void plants_tick(server *s)
{
    int64_t now = plat_time_unix();
    for (int i = 0; i < MAX_PLANTS; i++) {
        plant_t *p = &s->plant[i];
        if (!p->used) continue;
        int st = (int)plant_stage_at(p->sp, p->d.sown, now);
        if (st == PLANT_DEAD) {
            char line[64];
            snprintf(line, sizeof line, "UNPLANT %d %d", p->d.gx, p->d.gy);
            db_plant_delete(s->db, p->d.id);
            p->used = 0;
            broadcast(s, NULL, line);
        } else if (st != p->stage) {
            p->stage = st;
            plant_send(s, NULL, p);
        }
    }
}

static int garden_allowed(server *s, client_t *c, int gx, int gy)
{
    int owner = db_garden_owner(s->db, gx, gy);
    return owner == 0 || (owner > 0 && owner == c->ch.id);
}

static void do_sow(server *s, client_t *c, int dir, const char *species)
{
    int gx, gy;
    const plant_species *sp = plant_find(species);
    if (!sp) { send_line(c, "ERR pianta sconosciuta"); return; }
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return;
    gx += DXS[dir]; gy += DYS[dir];
    if (db_garden_owner(s->db, gx, gy) < 0) { send_line(c, "ERR qui non si coltiva"); return; }
    if (!garden_allowed(s, c, gx, gy)) { send_line(c, "ERR giardino di un altro"); return; }
    if (plant_at(s, gx, gy)) { send_line(c, "ERR c'e' gia' una pianta"); return; }
    int64_t now = plat_time_unix();
    if (plant_can_sow(sp, now) != 0) { send_line(c, "ERR stagione sbagliata"); return; }
    char seed[40];
    snprintf(seed, sizeof seed, "seed_%s", species);
    if (db_inv_add(s->db, c->ch.id, seed, -1) != 0) { send_line(c, "ERR nessun seme"); return; }
    db_plant d = { 0, gx, gy, c->ch.id, "", now, 0 };
    snprintf(d.species, sizeof d.species, "%s", species);
    plant_t *p = NULL;
    if (db_plant_create(s->db, &d) != 0 || !(p = plant_add(s, &d))) {
        if (d.id) db_plant_delete(s->db, d.id);
        db_inv_add(s->db, c->ch.id, seed, 1);
        send_line(c, "ERR database");
        return;
    }
    plant_send(s, NULL, p);
    skill_use(s, c, "farming");
    heavy_action(s, c);
    broadcast_work(s, c, WORK_DIG);
    send_line(c, "OK SOW %d %d", gx, gy);
}

/* Raccolta con ACTION sul riquadro della pianta. Ritorna 1 se c'era una pianta. */
static int player_harvest(server *s, client_t *c, int dir)
{
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    plant_t *p = plant_at(s, gx + DXS[dir], gy + DYS[dir]);
    if (!p) return 0;
    int64_t now = plat_time_unix();
    if (!garden_allowed(s, c, p->d.gx, p->d.gy)) { send_line(c, "ERR giardino di un altro"); return 1; }
    if (plant_stage_at(p->sp, p->d.sown, now) != PLANT_RIPE) { send_line(c, "ERR non ancora matura"); return 1; }
    if (p->d.last_harvest && p->d.last_harvest / AGRI_SEASON_S == now / AGRI_SEASON_S) {
        send_line(c, "ERR gia' raccolta in questa stagione"); return 1;
    }
    int qty = p->sp->perennial ? 5 : 3;            /* PLACEHOLDER: resa non fissata dalla specifica */
    char fruit[40];
    snprintf(fruit, sizeof fruit, "fruit_%s", p->d.species);
    if (!room_for(s, c, fruit)) { send_line(c, "ERR borsa piena"); return 1; }
    db_inv_add(s->db, c->ch.id, fruit, qty);
    p->d.last_harvest = now;
    db_plant_set_harvest(s->db, p->d.id, now);
    skill_use(s, c, "farming");
    broadcast_work(s, c, WORK_HANDS);
    send_line(c, "EV HARVEST:%s:%d", p->d.species, qty);
    return 1;
}

/* Estrattore di semi: il frutto viene consumato (punto aperto, scelta piu' prudente). */
static void do_extract(server *s, client_t *c, const char *species)
{
    const plant_species *sp = plant_find(species);
    if (!sp) { send_line(c, "ERR pianta sconosciuta"); return; }
    if (!lg_near_named(s->lw, c->obj, "estrattore")) { send_line(c, "ERR serve l'estrattore di semi"); return; }
    if (sp->seed_yield <= 0) { send_line(c, "ERR questo frutto non da' semi"); return; }
    char fruit[40], seed[40];
    snprintf(fruit, sizeof fruit, "fruit_%s", species);
    snprintf(seed, sizeof seed, "seed_%s", species);
    if (db_inv_get(s->db, c->ch.id, fruit) < 1) { send_line(c, "ERR nessun frutto"); return; }
    if (!room_after(s, c, seed, fruit, 1, NULL, 0)) { send_line(c, "ERR borsa piena"); return; }
    if (db_inv_add(s->db, c->ch.id, fruit, -1) != 0) { send_line(c, "ERR nessun frutto"); return; }
    db_inv_add(s->db, c->ch.id, seed, sp->seed_yield);
    send_line(c, "OK EXTRACT %s %d", species, sp->seed_yield);
}

/* ---- risorse del mondo: alberi spontanei e rocce ---- */
static int res_is_tree(const res_t *r) { return strcmp(r->d.kind, "roccia") != 0; }
static int res_is_oak(const res_t *r)  { return strcmp(r->d.kind, "quercia") == 0; }

static int res_stage(const res_t *r, int64_t now)
{
    if (!res_is_tree(r)) return 0;
    return (int)tree_stage_at(tree_age_years(r->d.planted, now), res_is_oak(r));
}

static void res_send(server *s, client_t *only, const res_t *r)
{
    char line[96];
    snprintf(line, sizeof line, "RES %d %d %s %d %d", r->d.gx, r->d.gy, r->d.kind, r->stage, r->present);
    if (only) send_line(only, "%s", line);
    else broadcast(s, NULL, line);
}

/* Mette o toglie il tronco/la roccia dalla griglia logica. L'humus non blocca. */
static void res_sync_obj(server *s, res_t *r)
{
    int want = r->present;
    int pos_x, pos_y, placed = lg_obj_pos(s->lw, r->obj, &pos_x, &pos_y) == 0;
    if (want && !placed) lg_obj_place(s->lw, r->obj, r->d.gx, r->d.gy, NULL, NULL);
    if (!want && placed) lg_obj_remove(s->lw, r->obj);
    lg_obj_set_blocking(s->lw, r->obj, r->present && r->stage != TREE_ST_HUMUS);
}

/* Ricrescita, invecchiamento e rinnovo dall'humus: tutto per differenza di tempo. */
static void res_update(server *s, res_t *r, int64_t now, int announce)
{
    int changed = 0;
    /* ricresce solo se il riquadro e' libero: un tronco non deve traboccare altrove */
    if (!r->present && now >= r->d.regrow_at && !lg_first_obj_at(s->lw, r->d.gx, r->d.gy)) {
        r->present = 1;
        if (res_is_tree(r)) r->d.planted = now;           /* ricresce un albero giovane */
        r->d.regrow_at = 0;
        db_resource_save(s->db, &r->d);
        changed = 1;
    }
    if (r->present && res_is_tree(r) && !res_is_oak(r) && tree_age_years(r->d.planted, now) >= TREE_RENEW_AGE) {
        r->d.planted = now;                                /* dall'humus nasce un nuovo albero */
        db_resource_save(s->db, &r->d);
    }
    int st = res_stage(r, now);
    if (st != r->stage) { r->stage = st; changed = 1; }
    if (changed || !announce) res_sync_obj(s, r);
    if (changed && announce) res_send(s, NULL, r);
}

static void res_tick(server *s)
{
    int64_t now = plat_time_unix();
    for (int i = 0; i < MAX_RES; i++) if (s->res[i].used) res_update(s, &s->res[i], now, 1);
}

static void res_load(server *s)
{
    static db_resource rows[MAX_RES];
    int n = db_resources_load(s->db, rows, MAX_RES);
    int64_t now = plat_time_unix();
    for (int i = 0; i < n; i++) {
        res_t *r = &s->res[i];
        memset(r, 0, sizeof *r);
        r->d = rows[i];
        r->obj = lg_obj_create(s->lw, 1, 1, "");          /* livello del cammino: il tronco blocca il passo */
        if (!r->obj) continue;
        r->used = 1;
        r->present = r->d.regrow_at <= now;
        if (r->present && r->d.regrow_at) { r->d.regrow_at = 0; if (res_is_tree(r)) r->d.planted = now; db_resource_save(s->db, &r->d); }
        r->stage = res_stage(r, now);
        res_update(s, r, now, 0);
    }
}

/* Le azioni faticose esercitano la forza: un punto ogni cfg.strength_actions. */
static void heavy_action(server *s, client_t *c)
{
    if (s->cfg.strength_actions > 0 && ++c->heavy >= s->cfg.strength_actions) {
        c->heavy = 0;
        c->st.strength++;
        send_stats(c);
    }
}

static int skill_level(server *s, client_t *c, const char *name)
{
    int lv; long pt;
    db_skill_load(s->db, c->ch.id, name, &lv, &pt);
    return lv;
}

/* ACTION su un albero o una roccia di fronte. Ritorna 1 se c'era una risorsa. */
static int player_gather(server *s, client_t *c, int dir)
{
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return 0;
    gx += DXS[dir]; gy += DYS[dir];
    res_t *r = NULL;
    for (int i = 0; i < MAX_RES && !r; i++)
        if (s->res[i].used && s->res[i].present && s->res[i].d.gx == gx && s->res[i].d.gy == gy) r = &s->res[i];
    if (!r) return 0;
    if (tired(c, s->cfg.stamina_heavy)) return 1;
    broadcast_work(s, c, res_is_tree(r) && r->stage != TREE_ST_HUMUS ? WORK_CHOP : WORK_DIG);
    int64_t now = plat_time_unix();
    if (!res_is_tree(r)) {
        mining_yield y = mining_roll(rnd(s) % 1000000u);
        int need = (y.stone && !room_for(s, c, "stone")) + (y.ore && db_inv_get(s->db, c->ch.id, y.ore) <= 0) +
                   (y.gem && db_inv_get(s->db, c->ch.id, y.gem) <= 0);
        if (need > slots_free(s, c) && need > 0) { send_line(c, "ERR borsa piena"); return 1; }
        char ev[128];
        int n = snprintf(ev, sizeof ev, "EV MINE:stone:%d", y.stone);
        db_inv_add(s->db, c->ch.id, "stone", y.stone);
        if (y.ore) { db_inv_add(s->db, c->ch.id, y.ore, 1); n += snprintf(ev + n, sizeof ev - (size_t)n, ":%s", y.ore); }
        if (y.gem) { db_inv_add(s->db, c->ch.id, y.gem, 1); snprintf(ev + n, sizeof ev - (size_t)n, ":%s", y.gem); }
        send_line(c, "%s", ev);
        skill_use(s, c, "mining");
    } else if (r->stage == TREE_ST_HUMUS) {
        if (!room_for(s, c, "humus")) { send_line(c, "ERR borsa piena"); return 1; }
        db_inv_add(s->db, c->ch.id, "humus", 1);
        send_line(c, "EV GATHER:humus:1");
        r->d.planted = now;                                /* raccolto l'humus, rinasce l'albero */
        db_resource_save(s->db, &r->d);
        res_update(s, r, now, 1);
        skill_use(s, c, "woodcutting");
        heavy_action(s, c);
        return 1;
    } else {
        int need = tree_min_cut_level(tree_age_years(r->d.planted, now), res_is_oak(r));
        if (skill_level(s, c, "woodcutting") < need) { send_line(c, "ERR serve taglio livello %d", need); return 1; }
        const char *what = r->stage == TREE_ST_DRY ? "dry_wood" : "wood";
        int qty = r->stage == TREE_ST_MILLENNIAL ? 10 : r->stage == TREE_ST_ANCIENT ? 6 : 3;   /* PLACEHOLDER */
        if (!room_for(s, c, what)) { send_line(c, "ERR borsa piena"); return 1; }
        db_inv_add(s->db, c->ch.id, what, qty);
        send_line(c, "EV GATHER:%s:%d", what, qty);
        skill_use(s, c, "woodcutting");
    }
    heavy_action(s, c);
    r->present = 0;
    r->d.regrow_at = now + (r->d.respawn_s > 0 ? r->d.respawn_s : 300);
    db_resource_save(s->db, &r->d);
    res_sync_obj(s, r);
    res_send(s, NULL, r);
    return 1;
}

/* Cibo e pozioni: cura, buff temporaneo, antidoto. */
/* Mercante: BUY merce [quantita'] accanto all'oggetto "mercante"; il marchiato non compra. */
static void do_buy(server *s, client_t *c, const char *item, int qty)
{
    int price = shop_price(item);
    if (price < 0) { send_line(c, "ERR non in vendita"); return; }
    if (qty < 1 || qty > 99) { send_line(c, "ERR quantita' non valida"); return; }
    if (!lg_near_named(s->lw, c->obj, "mercante")) { send_line(c, "ERR serve il mercante"); return; }
    if (c->ch.mark_until > plat_time_unix()) { send_line(c, "ERR sei marchiato: nessuno ti vende o ti serve"); return; }
    if (!room_for(s, c, item)) { send_line(c, "ERR borsa piena"); return; }
    if (db_inv_add(s->db, c->ch.id, COIN_ITEM, -(long)price * qty) != 0) { send_line(c, "ERR servono %d monete", price * qty); return; }
    db_inv_add(s->db, c->ch.id, item, qty);
    send_line(c, "OK BUY %s %d %ld", item, qty, db_inv_get(s->db, c->ch.id, COIN_ITEM));
}

/* Pietra del soccorso: anche da inabili riporta al villaggio (punto di comparsa) con un quarto della vita.
 * Il marchiato non puo' usarla. */
static void do_rescue_stone(server *s, client_t *c)
{
    if (c->ch.mark_until > plat_time_unix()) { send_line(c, "ERR sei marchiato: la pietra non risponde"); return; }
    if (!c->incap) { send_line(c, "ERR la pietra serve solo agli inabili"); return; }
    if (db_inv_add(s->db, c->ch.id, "rescue_stone", -1) != 0) { send_line(c, "ERR non ne hai"); return; }
    lg_teleport(s->lw, c->obj, s->cfg.spawn_x, s->cfg.spawn_y);
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) == 0) { c->ch.gx = gx; c->ch.gy = gy; }
    player_revive(c, 0.25);
    db_character_save(s->db, &c->ch);
    send_line(c, "EV RESCUESTONE");
}

static void do_use(server *s, client_t *c, const char *item)
{
    const consumable *k = consumable_find(item);
    if (!k) { send_line(c, "ERR non si consuma"); return; }
    if (db_inv_add(s->db, c->ch.id, item, -1) != 0) { send_line(c, "ERR non ne hai"); return; }
    if (k->heal > 0) {
        c->hp += k->heal;
        if (c->hp > c->maxhp) c->hp = c->maxhp;
        send_hp(c);
    }
    if (k->stat >= 0) {
        uint64_t now = plat_time_ms();
        int slot = -1;
        for (int i = 0; i < 6; i++) {                  /* stesso stat: si rinnova, non si somma */
            if (c->buff[i].stat == k->stat && c->buff[i].until_ms > now) { slot = i; break; }
            if (slot < 0 && (c->buff[i].stat < 0 || c->buff[i].until_ms <= now)) slot = i;
        }
        if (slot >= 0) {
            c->buff[slot].stat = k->stat;
            if (c->buff[slot].amount < k->amount || c->buff[slot].until_ms <= now) c->buff[slot].amount = k->amount;
            int secs = k->duration_s * s->cfg.buff_time_pct / 100;
            if (secs < 1) secs = 1;
            c->buff[slot].until_ms = now + (uint64_t)secs * 1000u;
            send_line(c, "BUFF %s %d %d", buff_stat_name(k->stat), c->buff[slot].amount, secs);
            gear_refresh(s, c, 0);                     /* il carico dipende dalla forza */
        }
    }
    if (k->cures_dot && c->dot_until_ms) { c->dot_kind = -1; c->dot_until_ms = 0; send_line(c, "DOTEND"); }
    send_line(c, "OK USE %s", item);
}

/* Scadenza dei buff e danno al secondo degli effetti nel tempo. */
static void effects_tick(server *s, client_t *c)
{
    uint64_t now = plat_time_ms();
    for (int i = 0; i < 6; i++)
        if (c->buff[i].stat >= 0 && c->buff[i].until_ms && c->buff[i].until_ms <= now) {
            send_line(c, "BUFFEND %s", buff_stat_name(c->buff[i].stat));
            c->buff[i].stat = -1;
            c->buff[i].until_ms = 0;
            gear_refresh(s, c, 0);
        }
    if (!c->dot_until_ms || c->incap) return;
    while (c->dot_next_ms <= now && c->dot_next_ms <= c->dot_until_ms) {
        c->hp -= c->dot_dps;
        c->hurt_ms = plat_time_ms();
        c->dot_next_ms += 1000;
        if (c->hp <= 0) { player_incapacitate(s, c); return; }
        send_hp(c);
    }
    if (now >= c->dot_until_ms) { c->dot_kind = -1; c->dot_until_ms = 0; send_line(c, "DOTEND"); }
}

/* Raffinazione all'inventario: REFINE <prodotto> vicino alla stazione della ricetta. */
static void do_refine(server *s, client_t *c, const char *product)
{
    const refine_recipe *rc = refine_find(product);
    if (!rc) { send_line(c, "ERR ricetta sconosciuta"); return; }
    /* si cucina al fuoco della piazza o a un camino (oggetto "cucina") */
    int near = lg_near_named(s->lw, c->obj, rc->station) ||
               (!strcmp(rc->station, "fuoco") && lg_near_named(s->lw, c->obj, "cucina"));
    if (!near) { send_line(c, "ERR serve %s", !strcmp(rc->station, "fuoco") ? "un fuoco o un camino" : rc->station); return; }
    if (db_inv_get(s->db, c->ch.id, rc->in1) < rc->qty1 || (rc->in2 && db_inv_get(s->db, c->ch.id, rc->in2) < rc->qty2)) {
        send_line(c, "ERR materiali insufficienti"); return;
    }
    if (!room_after(s, c, rc->product, rc->in1, rc->qty1, rc->in2, rc->qty2)) { send_line(c, "ERR borsa piena"); return; }
    if (db_inv_add(s->db, c->ch.id, rc->in1, -rc->qty1) != 0) { send_line(c, "ERR materiali insufficienti"); return; }
    if (rc->in2 && db_inv_add(s->db, c->ch.id, rc->in2, -rc->qty2) != 0) {
        db_inv_add(s->db, c->ch.id, rc->in1, rc->qty1);
        send_line(c, "ERR materiali insufficienti"); return;
    }
    db_inv_add(s->db, c->ch.id, rc->product, rc->out_qty);
    skill_use(s, c, "craft");
    broadcast_work(s, c, WORK_HANDS);
    send_line(c, "OK REFINE %s %d", rc->product, rc->out_qty);
}

static int name_ok(const char *n);

/* ---- proprieta': chiavi, guardiano, parola d'ordine ---- */
static db_property *prop_by_id(server *s, int id)
{
    for (int i = 0; i < s->nprop; i++) if (s->prop[i].id == id) return &s->prop[i];
    return NULL;
}

static int has_key(server *s, client_t *c, int prop_id)
{
    char key[32];
    snprintf(key, sizeof key, "key_%d", prop_id);
    return db_inv_get(s->db, c->ch.id, key) > 0;
}

/* 1 se il giocatore c (o un suo NPG) puo' entrare nel riquadro. Il proprietario entra sempre. */
static int may_enter(server *s, client_t *c, int gx, int gy, const char **why)
{
    for (int i = 0; i < s->npcell; i++) {
        if (s->pcell[i].gx != gx || s->pcell[i].gy != gy) continue;
        db_property *p = prop_by_id(s, s->pcell[i].property_id);
        if (!p || p->owner_id == c->ch.id) return 1;
        int key = has_key(s, c, p->id), said = 0;
        for (int k = 0; k < 4; k++) said |= c->pw_ok[k] == p->id;
        /* la verifica della parola e' gia' avvenuta con PASSWORD: qui basta sapere se e' stata accettata */
        if (property_may_enter(key, p->guardian_npc != 0, p->guard_hash[0] ? "x" : "", said ? "x" : "")) return 1;
        if (why) *why = key ? "il guardiano chiede la parola d'ordine" : "serve la chiave";
        return 0;
    }
    return 1;
}

static int dest_of(server *s, int obj, int dir, int *gx, int *gy)
{
    if (lg_obj_pos(s->lw, obj, gx, gy) != 0) return -1;
    *gx += DXS[dir]; *gy += DYS[dir];
    return 0;
}

static db_property *owned_prop(server *s, client_t *c, int id)
{
    db_property *p = prop_by_id(s, id);
    if (!p) { send_line(c, "ERR proprieta' sconosciuta"); return NULL; }
    if (p->owner_id != c->ch.id) { send_line(c, "ERR solo il proprietario"); return NULL; }
    return p;
}

static client_t *online_char(server *s, int char_id)
{
    for (int i = 0; i < MAX_CLIENTS; i++) if (s->cl[i].obj && s->cl[i].ch.id == char_id) return &s->cl[i];
    return NULL;
}

static void do_givekey(server *s, client_t *c, int id, const char *name, int revoke)
{
    db_property *p = owned_prop(s, c, id);
    if (!p) return;
    int target = db_character_id(s->db, name);
    if (target <= 0) { send_line(c, "ERR personaggio sconosciuto"); return; }
    char key[32];
    snprintf(key, sizeof key, "key_%d", id);
    client_t *t = online_char(s, target);
    if (revoke) {
        long q = db_inv_get(s->db, target, key);
        if (q > 0) db_inv_add(s->db, target, key, -q);
        if (t) send_line(t, "EV KEYREVOKED:%d", id);
        send_line(c, "OK REVOKEKEY %d %s", id, name);
    } else {
        db_inv_add(s->db, target, key, 1);
        if (t) send_line(t, "EV KEY:%d", id);
        send_line(c, "OK GIVEKEY %d %s", id, name);
    }
}

static npc_t *npc_by_id(server *s, client_t *c, int id);

static void do_guard(server *s, client_t *c, int id, int npc_id, const char *word)
{
    db_property *p = owned_prop(s, c, id);
    if (!p) return;
    npc_t *n = npc_by_id(s, c, npc_id);
    if (!n) { send_line(c, "ERR NPG non trovato"); return; }
    char h[AUTH_HASH_MAX] = "";
    if (strcmp(word, "-") != 0) {
        if (!name_ok(word)) { send_line(c, "ERR parola d'ordine non valida"); return; }
        if (auth_hash_key(word, h, sizeof h) != 0) { send_line(c, "ERR errore interno"); return; }
    }
    if (db_property_set_guard(s->db, id, n->d.id, h) != 0) { send_line(c, "ERR database"); return; }
    p->guardian_npc = n->d.id;
    snprintf(p->guard_hash, sizeof p->guard_hash, "%s", h);
    n->d.follow = 0;                               /* il guardiano resta alla proprieta' */
    db_npc_save(s->db, &n->d);
    send_line(c, "OK GUARD %d %d", id, n->d.id);
}

static void prop_clear_guard(server *s, db_property *p)
{
    db_property_set_guard(s->db, p->id, 0, "");
    p->guardian_npc = 0;
    p->guard_hash[0] = 0;
}

static void do_password(server *s, client_t *c, int id, const char *word)
{
    db_property *p = prop_by_id(s, id);
    if (!p || !p->guardian_npc) { send_line(c, "ERR nessun guardiano"); return; }
    if (p->guard_hash[0] && !auth_verify(word, p->guard_hash)) { send_line(c, "ERR parola d'ordine sbagliata"); return; }
    int k;
    for (k = 0; k < 4 && c->pw_ok[k] && c->pw_ok[k] != id; k++) ;
    if (k == 4) { memmove(c->pw_ok, c->pw_ok + 1, 3 * sizeof c->pw_ok[0]); k = 3; }
    c->pw_ok[k] = id;
    send_line(c, "OK PASSWORD %d", id);
}

static void send_props(server *s, client_t *c)
{
    for (int i = 0; i < s->nprop; i++) {
        db_property *p = &s->prop[i];
        int mine = p->owner_id == c->ch.id;
        if (!mine && !has_key(s, c, p->id)) continue;
        /* HP e scudo del guardiano: quelli del suo NPG (cresciuti col lavoro) se e' in memoria, x1000 */
        double hp = GUARD_BASE_HP, sh = GUARD_BASE_SHIELD;
        for (int k = 0; p->guardian_npc && k < MAX_NPCS; k++)
            if (s->npc[k].used && s->npc[k].d.id == p->guardian_npc) { hp = s->npc[k].d.hp; sh = s->npc[k].d.resistance; }
        send_line(c, "PROP %d %s %d %d %d %ld %ld", p->id, p->name, mine, has_key(s, c, p->id), p->guardian_npc,
                  p->guardian_npc ? guardian_stat((long)hp) : 0L, p->guardian_npc ? guardian_stat((long)sh) : 0L);
    }
    send_line(c, "PROPEND");
}

static int name_ok(const char *n);

/* ---- NPG: fedelta', cura, seguito ---- */
static const char *NPC_TYPE[] = { "mercenary", "slave", "golem" };
/* Dove si ottiene ogni tipo: oggetto del mondo vicino al quale si assolda/compra/costruisce. */
static const char *NPC_SOURCE[] = { "taverna", "schiavista", "banco" };

/* Applica la cura dal momento care_since a `now`: la fedelta' cresce per differenza di tempo. */
static void npc_accrue(server *s, db_npc *d, int64_t now)
{
    if (d->care_since > 0 && now > d->care_since) {
        int day = s->cfg.npc_day_s > 0 ? s->cfg.npc_day_s : 86400;
        npc_state st = { (npc_type)d->type, d->loyalty, d->companion };
        npc_apply_care(&st, (npc_care)d->care, (double)(now - d->care_since) / day);
        d->loyalty = st.loyalty;
        d->companion = st.companion;
    }
    d->care_since = now;
    /* esperienza dal compito in corso, anche offline */
    if (d->task && d->task_since > 0 && now > d->task_since) {
        int hour = s->cfg.npc_hour_s > 0 ? s->cfg.npc_hour_s : 3600;
        npc_body b = { d->hp, d->resistance, d->agility };
        npc_apply_work((npc_type)d->type, &b, (npc_task)d->task, (double)(now - d->task_since) / hour);
        d->hp = b.hp; d->resistance = b.resistance; d->agility = b.agility;
    }
    d->task_since = now;
}

static npc_t *npc_by_id(server *s, client_t *c, int id)
{
    int ci = (int)(c - s->cl);
    for (int i = 0; i < MAX_NPCS; i++)
        if (s->npc[i].used && s->npc[i].owner == ci && s->npc[i].d.id == id) return &s->npc[i];
    return NULL;
}

static int npc_count(server *s, client_t *c)
{
    int ci = (int)(c - s->cl), n = 0;
    for (int i = 0; i < MAX_NPCS; i++) n += s->npc[i].used && s->npc[i].owner == ci;
    return n;
}

static void npc_announce(server *s, npc_t *n)
{
    int x, y;
    if (lg_obj_pos(s->lw, n->obj, &x, &y) != 0) return;
    char line[96];
    snprintf(line, sizeof line, "ADD %d npc_%s %d %d %d", n->obj, n->d.name, x, y, n->dir);
    n->sent_x = x; n->sent_y = y; n->sent_dir = n->dir;
    broadcast(s, NULL, line);
}

/* Mette in mappa l'NPG accanto al proprietario. Ritorna 0 se ok. */
static int npc_spawn(server *s, client_t *c, const db_npc *d)
{
    int gx, gy;
    if (lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) return -1;
    for (int i = 0; i < MAX_NPCS; i++) {
        npc_t *n = &s->npc[i];
        if (n->used) continue;
        int obj = lg_obj_create(s->lw, 1, 0, "");      /* non bloccante: non sbarra la strada al proprietario */
        if (!obj) return -1;
        if (lg_obj_place(s->lw, obj, gx, gy, NULL, NULL) != 0) { lg_obj_destroy(s->lw, obj); return -1; }
        memset(n, 0, sizeof *n);
        n->used = 1; n->owner = (int)(c - s->cl); n->obj = obj; n->d = *d; n->dir = LG_DIR_DOWN;
        npc_announce(s, n);
        return 0;
    }
    return -1;
}

static void npc_unspawn(server *s, npc_t *n, int save)
{
    if (save) { npc_accrue(s, &n->d, plat_time_unix()); db_npc_save(s->db, &n->d); }
    char line[48];
    snprintf(line, sizeof line, "DEL %d", n->obj);
    lg_obj_destroy(s->lw, n->obj);
    n->used = 0;
    broadcast(s, NULL, line);
}

static void npcs_load(server *s, client_t *c)
{
    db_npc d[MAX_NPCS_PER_OWNER];
    int n = db_npcs_load(s->db, c->ch.id, d, MAX_NPCS_PER_OWNER);
    int64_t now = plat_time_unix();
    for (int i = 0; i < n; i++) {
        npc_accrue(s, &d[i], now);              /* anche il tempo trascorso offline conta */
        db_npc_save(s->db, &d[i]);
        npc_spawn(s, c, &d[i]);
    }
}

static void npcs_unload(server *s, client_t *c)
{
    int ci = (int)(c - s->cl);
    for (int i = 0; i < MAX_NPCS; i++)
        if (s->npc[i].used && s->npc[i].owner == ci) npc_unspawn(s, &s->npc[i], c->ch.id != 0);
}

static void send_npcs(server *s, client_t *c)
{
    int ci = (int)(c - s->cl);
    int64_t now = plat_time_unix();
    for (int i = 0; i < MAX_NPCS; i++) {
        npc_t *n = &s->npc[i];
        if (!n->used || n->owner != ci) continue;
        npc_accrue(s, &n->d, now);
        send_line(c, "NPC %d %d %s %s %.2f %d %d %d %.2f %.2f %.2f %s", n->d.id, n->obj, n->d.name, NPC_TYPE[n->d.type],
                  n->d.loyalty, n->d.companion, n->d.care, n->d.follow, n->d.hp, n->d.resistance, n->d.agility,
                  npc_task_name(n->d.task));
    }
    send_line(c, "NPCEND");
}

static void do_hire(server *s, client_t *c, const char *type, const char *name)
{
    int t = -1;
    for (int i = 0; i < 3; i++) if (!strcmp(type, NPC_TYPE[i])) t = i;
    if (t < 0) { send_line(c, "ERR tipo di NPG sconosciuto"); return; }
    if (!name_ok(name) || strlen(name) > 20) { send_line(c, "ERR nome non valido"); return; }
    if (!lg_near_named(s->lw, c->obj, NPC_SOURCE[t])) { send_line(c, "ERR serve %s", NPC_SOURCE[t]); return; }
    if (npc_count(s, c) >= MAX_NPCS_PER_OWNER) { send_line(c, "ERR troppi NPG"); return; }
    if (t != NPC_GOLEM && c->ch.mark_until > plat_time_unix()) {      /* il marchiato non commercia con gli NPG */
        send_line(c, "ERR sei marchiato: nessuno ti vende o ti serve"); return;
    }
    /* il golem si costruisce con un nucleo alchemico; mercenari e schiavi si pagano in monete */
    int price = t == NPC_MERCENARY ? s->cfg.price_mercenary : t == NPC_SLAVE ? s->cfg.price_slave : 0;
    if (t == NPC_GOLEM && db_inv_add(s->db, c->ch.id, "golem_core", -1) != 0) { send_line(c, "ERR serve un nucleo di golem"); return; }
    if (price > 0 && db_inv_add(s->db, c->ch.id, COIN_ITEM, -price) != 0) { send_line(c, "ERR servono %d monete", price); return; }
    db_npc d;
    memset(&d, 0, sizeof d);
    npc_state st;
    npc_init(&st, (npc_type)t);
    d.owner_id = c->ch.id; d.type = t; d.loyalty = st.loyalty; d.companion = st.companion;
    d.care = CARE_BREAD_WATER; d.care_since = plat_time_unix(); d.follow = 1;
    npc_body b;
    npc_body_init(&b);
    d.hp = b.hp; d.resistance = b.resistance; d.agility = b.agility; d.task = TASK_NONE; d.task_since = d.care_since;
    snprintf(d.name, sizeof d.name, "%s", name);
    if (db_npc_create(s->db, &d) != 0 || npc_spawn(s, c, &d) != 0) {
        if (d.id) db_npc_delete(s->db, c->ch.id, d.id);
        if (t == NPC_GOLEM) db_inv_add(s->db, c->ch.id, "golem_core", 1);
        if (price > 0) db_inv_add(s->db, c->ch.id, COIN_ITEM, price);
        send_line(c, "ERR nessun posto");
        return;
    }
    send_line(c, "OK HIRE %d", d.id);
}

static void do_care(server *s, client_t *c, int id, int care)
{
    npc_t *n = npc_by_id(s, c, id);
    if (!n) { send_line(c, "ERR NPG non trovato"); return; }
    if (care < CARE_BREAD_WATER || care > CARE_MEAT_ROAST) { send_line(c, "ERR cura non valida"); return; }
    npc_accrue(s, &n->d, plat_time_unix());      /* il periodo precedente vale con la cura precedente */
    n->d.care = care;
    db_npc_save(s->db, &n->d);
    send_line(c, "OK CARE %d %d", id, care);
}

static void do_follow(server *s, client_t *c, int id, int on)
{
    npc_t *n = npc_by_id(s, c, id);
    if (!n) { send_line(c, "ERR NPG non trovato"); return; }
    n->d.follow = on != 0;
    db_npc_save(s->db, &n->d);
    send_line(c, "OK FOLLOW %d %d", id, n->d.follow);
}

/* Compito: l'NPG va in miniera o a caccia (smette di seguire) e cresce con il tempo; "none" lo richiama. */
static void do_task(server *s, client_t *c, int id, const char *task)
{
    npc_t *n = npc_by_id(s, c, id);
    if (!n) { send_line(c, "ERR NPG non trovato"); return; }
    int t = npc_task_parse(task);
    if (t < 0) { send_line(c, "ERR compito sconosciuto"); return; }
    npc_accrue(s, &n->d, plat_time_unix());      /* il periodo precedente vale con il compito precedente */
    n->d.task = t;
    n->d.follow = t == TASK_NONE;
    db_npc_save(s->db, &n->d);
    send_line(c, "OK TASK %d %s", id, npc_task_name(t));
}

static void do_dismiss(server *s, client_t *c, int id)
{
    npc_t *n = npc_by_id(s, c, id);
    if (!n) { send_line(c, "ERR NPG non trovato"); return; }
    for (int i = 0; i < s->nprop; i++) if (s->prop[i].guardian_npc == id) prop_clear_guard(s, &s->prop[i]);
    db_npc_delete(s->db, c->ch.id, id);
    npc_unspawn(s, n, 0);
    send_line(c, "OK DISMISS %d", id);
}

/* Gli NPG che seguono si avvicinano al proprietario; se e' troppo lontano (teletrasporto) lo raggiungono. */
static void npcs_tick(server *s)
{
    for (int i = 0; i < MAX_NPCS; i++) {
        npc_t *n = &s->npc[i];
        if (!n->used) continue;
        client_t *o = &s->cl[n->owner];
        int ox, oy, x, y;
        if (!o->obj || lg_obj_pos(s->lw, o->obj, &ox, &oy) != 0 || lg_obj_pos(s->lw, n->obj, &x, &y) != 0) continue;
        if (n->step_cd > 0) n->step_cd--;
        int dist = abs(ox - x) + abs(oy - y);
        if (n->d.follow && n->step_cd == 0 && dist > 1) {
            n->step_cd = s->cfg.move_ticks + 1;
            if (dist > 8) {
                lg_obj_remove(s->lw, n->obj);
                if (lg_obj_place(s->lw, n->obj, ox, oy, NULL, NULL) != 0) lg_obj_place(s->lw, n->obj, x, y, NULL, NULL);
            } else {
                int dx = ox - x, dy = oy - y;
                int d1 = abs(dx) >= abs(dy) ? (dx > 0 ? LG_DIR_RIGHT : LG_DIR_LEFT) : (dy > 0 ? LG_DIR_DOWN : LG_DIR_UP);
                int d2 = abs(dx) >= abs(dy) ? (dy > 0 ? LG_DIR_DOWN : LG_DIR_UP) : (dx > 0 ? LG_DIR_RIGHT : LG_DIR_LEFT);
                int tx, ty;
                n->dir = d1;
                if ((dest_of(s, n->obj, d1, &tx, &ty) != 0 || !may_enter(s, o, tx, ty, NULL) || !lg_step(s->lw, n->obj, (lg_dir)d1)) &&
                    (d1 == LG_DIR_UP || d1 == LG_DIR_DOWN ? dx : dy) != 0) {
                    n->dir = d2;
                    if (dest_of(s, n->obj, d2, &tx, &ty) == 0 && may_enter(s, o, tx, ty, NULL)) lg_step(s->lw, n->obj, (lg_dir)d2);
                }
            }
        }
        if (lg_obj_pos(s->lw, n->obj, &x, &y) == 0 && (x != n->sent_x || y != n->sent_y || n->dir != n->sent_dir)) {
            char line[64];
            snprintf(line, sizeof line, "POS %d %d %d %d", n->obj, x, y, n->dir);
            n->sent_x = x; n->sent_y = y; n->sent_dir = n->dir;
            broadcast(s, NULL, line);
        }
    }
}


/* ---- account: registrazione, accesso, reset password ---- */
static lockout_t *lock_for(server *s, const char *user, int create)
{
    lockout_t *free_slot = NULL;
    for (int i = 0; i < MAX_LOCKOUTS; i++) {
        if (s->lock[i].user[0] && strcmp(s->lock[i].user, user) == 0) return &s->lock[i];
        if (!s->lock[i].user[0] && !free_slot) free_slot = &s->lock[i];
    }
    if (create && free_slot) { snprintf(free_slot->user, sizeof free_slot->user, "%s", user); free_slot->fails = 0; free_slot->until = 0; }
    return create ? free_slot : NULL;
}

static int locked_out(server *s, const char *user)
{
    lockout_t *l = lock_for(s, user, 0);
    return l && l->until > plat_time_unix();
}

static void note_failure(server *s, const char *user)
{
    lockout_t *l = lock_for(s, user, 1);
    if (!l) return;
    if (++l->fails >= 5) { l->until = plat_time_unix() + 60; l->fails = 0; }   /* 5 errori: 60 secondi di pausa */
}

static void note_success(server *s, const char *user)
{
    lockout_t *l = lock_for(s, user, 0);
    if (l) memset(l, 0, sizeof *l);
}

/* Ritornano 0 se ok, altrimenti scrivono il messaggio (senza dettagli che aiutino un attaccante). */
int srv_account_register(server *s, const char *user, const char *pw, const char *email, const char *key,
                            char *err, size_t errn)
{
    if (!auth_valid_username(user)) { snprintf(err, errn, "nome utente non valido (3-24 lettere, cifre o _)"); return -1; }
    if (!auth_valid_password(pw))   { snprintf(err, errn, "password non valida (8-64 caratteri, senza spazi)"); return -1; }
    if (!auth_valid_email(email))   { snprintf(err, errn, "e-mail non valida"); return -1; }
    if (!auth_valid_machine_key(key)) { snprintf(err, errn, "chiave macchina non valida"); return -1; }
    char ph[AUTH_HASH_MAX], mh[AUTH_HASH_MAX];
    if (auth_hash_password(pw, ph, sizeof ph) != 0 || auth_hash_key(key, mh, sizeof mh) != 0) {
        snprintf(err, errn, "errore interno"); return -1;
    }
    int rc = db_account_create(s->db, user, ph, email, mh);
    if (rc == -2) { snprintf(err, errn, "nome utente o e-mail gia' registrati"); return -1; }
    if (rc != 0) { snprintf(err, errn, "errore del database"); return -1; }
    return 0;
}

int srv_account_check_login(server *s, const char *user, const char *pw, char *err, size_t errn)
{
    db_account a;
    if (locked_out(s, user)) { snprintf(err, errn, "troppi tentativi: riprova fra un minuto"); return -1; }
    if (!auth_valid_username(user) || db_account_get(s->db, user, &a) != 1 || !auth_verify(pw, a.pass_hash)) {
        note_failure(s, user);
        snprintf(err, errn, "utente o password errati");     /* stessa risposta per utente inesistente */
        return -1;
    }
    note_success(s, user);
    return 0;
}

void srv_account_reset_request(server *s, const char *user, const char *key)
{
    db_account a;
    if (!auth_valid_username(user) || !auth_valid_machine_key(key) || db_account_get(s->db, user, &a) != 1) return;
    if (!auth_verify(key, a.machine_hash)) return;              /* solo dalla macchina che ha creato l'account */
    char code[8], ch[AUTH_HASH_MAX], body[400];
    if (auth_reset_code(code) != 0 || auth_hash_key(code, ch, sizeof ch) != 0) return;
    if (db_account_set_reset(s->db, user, ch, (long long)plat_time_unix() + (long long)s->cfg.reset_minutes * 60, 0) != 0) return;
    snprintf(body, sizeof body,
             "Ciao %s,\n\nil codice per reimpostare la password di altworld e': %s\n"
             "Vale %d minuti. Se non l'hai chiesto tu, ignora questo messaggio.\n", user, code, s->cfg.reset_minutes);
    mail_send(&s->mail, a.email, "codice di reset della password", body);
}

int srv_account_reset_do(server *s, const char *user, const char *code, const char *newpw, const char *key,
                            char *err, size_t errn)
{
    db_account a;
    snprintf(err, errn, "codice non valido o scaduto");
    if (!auth_valid_username(user) || !auth_valid_machine_key(key) || db_account_get(s->db, user, &a) != 1) return -1;
    if (!auth_verify(key, a.machine_hash) || !a.reset_hash[0] || a.reset_expires < plat_time_unix() || a.reset_tries >= 5) return -1;
    if (!auth_verify(code, a.reset_hash)) {
        db_account_reset_tries(s->db, user, a.reset_tries + 1);
        return -1;
    }
    if (!auth_valid_password(newpw)) { snprintf(err, errn, "password non valida (8-64 caratteri, senza spazi)"); return -1; }
    char ph[AUTH_HASH_MAX];
    if (auth_hash_password(newpw, ph, sizeof ph) != 0 || db_account_set_password(s->db, user, ph) != 0) {
        snprintf(err, errn, "errore interno");
        return -1;
    }
    return 0;
}

static int name_ok(const char *n)
{
    size_t l = strlen(n);
    if (l < 1 || l > 24) return 0;
    for (; *n; n++)
        if (!((*n >= 'a' && *n <= 'z') || (*n >= 'A' && *n <= 'Z') || (*n >= '0' && *n <= '9') || *n == '_')) return 0;
    return 1;
}

static void do_hello(server *s, client_t *c, const char *name);
void srv_login_client(server *s, client_t *c, const char *user)
{
    snprintf(c->user, sizeof c->user, "%s", user);
    c->authed = 1;
    do_hello(s, c, user);
}

static void do_hello(server *s, client_t *c, const char *name)
{
    if (c->obj) return;
    if (!name_ok(name)) { send_line(c, "ERR nome non valido"); return; }
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (s->cl[i].obj && strcmp(s->cl[i].name, name) == 0) { send_line(c, "ERR nome gia' in uso"); return; }

    db_character ch;
    memset(&ch, 0, sizeof ch);
    int found = db_character_load(s->db, name, &ch);
    if (found < 0) { send_line(c, "ERR database"); return; }
    if (!found) {
        snprintf(ch.name, sizeof ch.name, "%s", name);
        ch.gx = s->cfg.spawn_x; ch.gy = s->cfg.spawn_y; ch.dir = LG_DIR_DOWN;
    }
    int id = lg_obj_create(s->lw, 1, 1, "");
    int gx, gy;
    if (!id || lg_obj_place(s->lw, id, ch.gx, ch.gy, &gx, &gy) != 0) {
        if (id) lg_obj_destroy(s->lw, id);
        send_line(c, "ERR nessun posto");
        return;
    }
    c->obj = id; c->ch = ch; c->dir = ch.dir; c->want_dir = -1;
    c->dot_kind = -1;
    for (int i = 0; i < 6; i++) c->buff[i].stat = -1;
    snprintf(c->name, sizeof c->name, "%s", name);
    c->sent_x = gx; c->sent_y = gy; c->sent_dir = c->dir;
    db_character_save(s->db, &c->ch);
    if (db_stats_load(s->db, c->ch.id, &c->st) != 0) memset(&c->st, 0, sizeof c->st);
    db_skill_load(s->db, c->ch.id, "walk", &c->walk_level, &c->walk_points);

    {
        derived_stats d;
        stats_derive(&(stats){ c->st.strength, c->st.agility, c->st.dexterity, c->st.intellect, c->st.luck }, 100.0, &d);
        c->maxhp = s->cfg.player_hp > 0 ? s->cfg.player_hp : d.vitality;
        c->hp = c->maxhp;
    }
    c->sta = c->stamax = s->cfg.stamina_base;
    send_line(c, "WELCOME %d %d %d %d", id, gx, gy, c->dir);
    send_hp(c);
    send_sta(c);
    if (c->ch.incap_start > 0) {                  /* il timer dell'inabilita' scorre anche offline */
        life_state st = life_state_at(c->ch.incap_start, c->ch.incap_days, plat_time_unix(), 0);
        if (st == DEAD_FOR_GOOD) {
            db_character_wipe(s->db, c->ch.id);
            c->ch.id = 0; c->ch.incap_start = 0; c->ch.gx = s->cfg.spawn_x; c->ch.gy = s->cfg.spawn_y;
            db_character_save(s->db, &c->ch);
            db_stats_load(s->db, c->ch.id, &c->st);
            send_line(c, "EV DEATH:definitiva");
        } else if (st == INCAPACITATED) {
            c->incap = 1; c->hp = 0;
            send_hp(c);
            send_line(c, "STATE incap %ld", (long)((c->ch.incap_days * 86400.0) - (plat_time_unix() - c->ch.incap_start)));
        } else { c->ch.incap_start = 0; c->ch.incap_days = 0; }
    }
    send_stats(c);
    send_line(c, "SKILL walk %d %ld", c->walk_level, c->walk_points);
    for (int i = 0; i < s->nsafe; i++)
        send_line(c, "SAFE %d %d %d %d %s", s->safe[i].x1, s->safe[i].y1, s->safe[i].x2, s->safe[i].y2, s->safe[i].name);
    if (c->ch.mark_until > plat_time_unix()) send_mark(c);
    char line[96];
    for (int i = 0; i < MAX_CLIENTS; i++) {          /* gli altri al nuovo arrivato */
        client_t *o = &s->cl[i];
        if (o->obj && o != c) send_line(c, "ADD %d %s %d %d %d", o->obj, o->name, o->sent_x, o->sent_y, o->dir);
    }
    for (int i = 0; i < MAX_MOBS; i++) {
        mob_t *m = &s->mob[i];
        int x, y;
        if (m->used && m->alive && lg_obj_pos(s->lw, m->obj, &x, &y) == 0)
            send_line(c, "ADD %d mob_%s %d %d %d", m->obj, m->kind, x, y, m->dir);
    }
    for (int i = 0; i < MAX_NPCS; i++) {
        npc_t *n = &s->npc[i];
        if (n->used) send_line(c, "ADD %d npc_%s %d %d %d", n->obj, n->d.name, n->sent_x, n->sent_y, n->dir);
    }
    for (int i = 0; i < MAX_FOLK; i++) {
        folk_t *f = &s->folk[i];
        if (f->used) send_line(c, "ADD %d npc_%s %d %d %d", f->obj, f->kind, f->sent_x, f->sent_y, f->sent_dir);
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *o = &s->cl[i];
        if (o->obj && o != c && o->incap && !o->dead) send_line(c, "HELP %d %s", o->obj, o->name);
        if (o->obj && o != c && o->gear_mask) {
            char gl[256];
            send_line(c, "GEAR %d %d", o->obj, o->gear_mask);
            gearmat_line(o->obj, o->gear_mat, gl, sizeof gl);
            send_line(c, "%s", gl);
            if (o->weapon_kind >= 0) send_line(c, "WEAPON %d %s", o->obj, item_kind_name((item_kind)o->weapon_kind));
        }
    }
    snprintf(line, sizeof line, "ADD %d %s %d %d %d", id, name, gx, gy, c->dir);
    broadcast(s, c, line);
    for (int i = 0; i < MAX_PLANTS; i++) if (s->plant[i].used) plant_send(s, c, &s->plant[i]);
    for (int i = 0; i < MAX_RES; i++) if (s->res[i].used) res_send(s, c, &s->res[i]);
    {
        groundctx g = { s, c };
        db_ground_counts(s->db, row_ground, &g);
    }
    c->weapon_kind = -1;                              /* mani nude: 0 sarebbe la spada */
    if (c->ch.id) { npcs_load(s, c); c->gear_mask = 0; memset(c->gear_mat, -1, sizeof c->gear_mat); gear_refresh(s, c, 1); }
}

void srv_handle_line(server *s, client_t *c, char *line)
{
    int d;
    if (!c->obj) {
        char u[40], pw[72], em[96], key[80], code[16], err[96];
        if (sscanf(line, "REGISTER %39s %71s %95s %79s", u, pw, em, key) == 4) {
            if (srv_account_register(s, u, pw, em, key, err, sizeof err) != 0) { send_line(c, "ERR %s", err); return; }
            send_line(c, "OK REGISTER");
            return;
        }
        if (sscanf(line, "LOGIN %39s %71s", u, pw) == 2) {
            if (c->fails >= 10) { c->dead = 1; return; }
            if (srv_account_check_login(s, u, pw, err, sizeof err) != 0) { c->fails++; send_line(c, "ERR %s", err); return; }
            snprintf(c->user, sizeof c->user, "%s", u);
            c->authed = 1;
            do_hello(s, c, u);
            return;
        }
        if (sscanf(line, "RESETREQ %39s %79s", u, key) == 2) {
            srv_account_reset_request(s, u, key);
            send_line(c, "OK RESETREQ");           /* sempre uguale: nessuna enumerazione degli utenti */
            return;
        }
        if (sscanf(line, "RESETDO %39s %15s %71s %79s", u, code, pw, key) == 4) {
            if (srv_account_reset_do(s, u, code, pw, key, err, sizeof err) != 0) { send_line(c, "ERR %s", err); return; }
            send_line(c, "OK RESETDO");
            return;
        }
        send_line(c, "ERR accesso richiesto");
        return;
    }
    {
        int run = 0;
        if (sscanf(line, "MOVE %d %d", &d, &run) >= 1 && d >= 0 && d <= 3) {
            if (!c->incap) { c->want_dir = d; c->want_run = run != 0; rest_stop(c, "up"); }
            return;
        }
    }
    if (sscanf(line, "RESCUE %d", &d) == 1 && d >= 0 && d <= 3) {
        if (!c->incap && !player_rescue(s, c, d)) send_line(c, "ERR nessun inabile davanti");
        return;
    }
    if (sscanf(line, "ACTION %d", &d) == 1 && d >= 0 && d <= 3) {
        if (c->incap) return;
        c->dir = d;
        if (c->resting) { rest_stop(c, "up"); return; }
        if (player_talk(s, c, d)) return;
        if (player_attack(s, c, d)) return;
        if (player_pvp(s, c, d)) return;
        if (player_harvest(s, c, d)) return;
        if (player_gather(s, c, d)) return;
        lg_action(s->lw, c->obj, (lg_dir)d);
        return;
    }
    {
        int mob, val;
        if (sscanf(line, "VOTE %d %d", &mob, &val) == 2) {
            int ci = (int)(c - s->cl);
            if (c->pending_vote == mob && val >= 0 && val <= 7)
                for (int i = 0; i < MAX_MOBS; i++)
                    if (s->mob[i].used && s->mob[i].obj == mob) s->mob[i].votes[ci] = val;
            return;
        }
    }
    if (strncmp(line, "INV", 3) == 0) { send_inventory(s, c); return; }
    {
        char k[24], m[24];
        int a, b;
        if (sscanf(line, "CRAFT %23s %23s", k, m) == 2) { do_craft(s, c, k, m); return; }
        if (sscanf(line, "FUSE %d %d", &a, &b) == 2) { do_fuse(s, c, a, b); return; }
        if (sscanf(line, "CUTGEM %23s", k) == 1) { do_cutgem(s, c, k); return; }
        if (sscanf(line, "HIRE %23s %23s", k, m) == 2) { do_hire(s, c, k, m); return; }
        if (sscanf(line, "INN %23s %23s", k, m) == 2) { if (!c->incap) do_inn(s, c, k, m); return; }
        if (sscanf(line, "INN %23s", k) == 1) { if (!c->incap) do_inn(s, c, k, ""); return; }
        if (sscanf(line, "SOW %d %23s", &a, k) == 2 && a >= 0 && a <= 3) { do_sow(s, c, a, k); return; }
        if (sscanf(line, "EXTRACT %23s", k) == 1) { do_extract(s, c, k); return; }
        if (sscanf(line, "REFINE %23s", k) == 1) { do_refine(s, c, k); return; }
        if (sscanf(line, "EQUIP %d", &a) == 1) { do_equip(s, c, a, 1); return; }
        if (sscanf(line, "USE %23s", k) == 1) {
            if (!strcmp(k, "rescue_stone")) do_rescue_stone(s, c);
            else if (!c->incap) do_use(s, c, k);
            return;
        }
        if (sscanf(line, "BUY %23s %d", k, &a) == 2) { if (!c->incap) do_buy(s, c, k, a); return; }
        if (sscanf(line, "BUY %23s", k) == 1) { if (!c->incap) do_buy(s, c, k, 1); return; }
        if (sscanf(line, "UNEQUIP %d", &a) == 1) { do_equip(s, c, a, 0); return; }
        if (sscanf(line, "PICKUP %d", &a) == 1 && a >= 0 && a <= 3) { if (!c->incap) do_pickup(s, c, a); return; }
        if (sscanf(line, "CARE %d %d", &a, &b) == 2) { do_care(s, c, a, b); return; }
        if (sscanf(line, "FOLLOW %d %d", &a, &b) == 2) { do_follow(s, c, a, b); return; }
        if (sscanf(line, "DISMISS %d", &a) == 1) { do_dismiss(s, c, a); return; }
        if (sscanf(line, "TASK %d %23s", &a, k) == 2) { do_task(s, c, a, k); return; }
        if (strcmp(line, "NPCS") == 0) { send_npcs(s, c); return; }
        if (strcmp(line, "PROPS") == 0) { send_props(s, c); return; }
        if (sscanf(line, "GIVEKEY %d %23s", &a, k) == 2) { do_givekey(s, c, a, k, 0); return; }
        if (sscanf(line, "REVOKEKEY %d %23s", &a, k) == 2) { do_givekey(s, c, a, k, 1); return; }
        if (sscanf(line, "GUARD %d %d %23s", &a, &b, k) == 3) { do_guard(s, c, a, b, k); return; }
        if (sscanf(line, "UNGUARD %d", &a) == 1) {
            db_property *p = owned_prop(s, c, a);
            if (p) { prop_clear_guard(s, p); send_line(c, "OK UNGUARD %d", a); }
            return;
        }
        if (sscanf(line, "PASSWORD %d %23s", &a, k) == 2) { do_password(s, c, a, k); return; }
        if (sscanf(line, "SOCKET %d %23s", &a, k) == 2) { do_socket(s, c, a, k); return; }
        if (strncmp(line, "COMPOSE ", 8) == 0) {
            char list[LINE_MAX_LEN], nm[32] = "";
            if (sscanf(line + 8, "%255s %31s", list, nm) >= 1) do_compose(s, c, list, nm);
            return;
        }
    }
    if (strncmp(line, "QUIT", 4) == 0) { c->dead = 1; return; }
    send_line(c, "ERR comando sconosciuto");
}

static void read_client(server *s, client_t *c)
{
    char tmp[128];
    for (;;) {
        int n = plat_tcp_recv(c->sock, tmp, sizeof tmp);
        if (n < 0) { c->dead = 1; return; }
        if (n == 0) return;
        for (int i = 0; i < n; i++) {
            if (tmp[i] == '\n') {
                c->rbuf[c->rlen] = 0;
                if (c->rlen && c->rbuf[c->rlen - 1] == '\r') c->rbuf[c->rlen - 1] = 0;
                srv_handle_line(s, c, c->rbuf);
                c->rlen = 0;
                if (c->dead) return;
            } else if (c->rlen < LINE_MAX_LEN - 1) {
                c->rbuf[c->rlen++] = tmp[i];
            } else {
                c->dead = 1;               /* riga troppo lunga: protocollo violato */
                return;
            }
        }
    }
}

/* ---- tick ---- */
static void tick(server *s)
{
    s->ticks++;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        if (!c->obj || c->dead) continue;
        effects_tick(s, c);
        if (c->sta < c->stamax && s->cfg.stamina_regen > 0 && !c->incap &&
            plat_time_ms() - c->run_ms > 600) {               /* rigenerazione (F + A + I), non mentre si corre */
            derived_stats d;
            stats_derive(&(stats){ c->st.strength, c->st.agility, c->st.dexterity, c->st.intellect, c->st.luck }, 100.0, &d);
            c->sta += s->cfg.stamina_regen * d.stamina_regen_mult * (1.0 + d.heal_speed_pct / 100.0) *
                      s->cfg.tick_ms / 1000.0 * (c->resting ? s->cfg.inn_rest_mult : 1);   /* intelletto: ripresa */
            if (c->sta > c->stamax) c->sta = c->stamax;
            if ((int)c->sta != c->sta_sent && (s->ticks % 4 == 0 || c->sta >= c->stamax)) send_sta(c);
        }
        if (!c->incap && c->hp > 0 && c->hp < c->maxhp && s->cfg.hp_regen_permille > 0 &&
            (c->resting || plat_time_ms() - c->hurt_ms > 10000)) {   /* guarigione naturale, 10 s dopo l'ultimo danno */
            derived_stats d;
            stats_derive(&(stats){ c->st.strength, c->st.agility, c->st.dexterity, c->st.intellect, c->st.luck }, 100.0, &d);
            int before = (int)c->hp;
            c->hp += c->maxhp * s->cfg.hp_regen_permille / 1000.0 * (1.0 + d.heal_speed_pct / 100.0) *
                     s->cfg.tick_ms / 1000.0 * (c->resting ? s->cfg.inn_rest_mult : 1);   /* intelletto: guarigione */
            if (c->hp > c->maxhp) c->hp = c->maxhp;
            if ((int)c->hp != before) send_hp(c);
        }
        if (c->resting && c->hp >= c->maxhp && c->sta >= c->stamax) rest_stop(c, "full");   /* riposato */
        if (c->cooldown > 0) c->cooldown--;
        if (c->attack_cd > 0) c->attack_cd--;
        if (c->want_dir >= 0 && c->cooldown == 0 && !c->incap) {
            int running = 0;
            c->dir = c->want_dir;
            int tx, ty;
            const char *why = NULL;
            if (dest_of(s, c->obj, c->want_dir, &tx, &ty) == 0 && !may_enter(s, c, tx, ty, &why)) {
                send_line(c, "ERR %s", why);
            } else if (lg_step(s->lw, c->obj, (lg_dir)c->want_dir)) {   /* il server decide: puo' fallire */
                if (c->want_run && s->cfg.run_speed_pct > 100 && c->sta >= s->cfg.stamina_run) {
                    running = 1;                                  /* corsa: piu' veloce, consuma stamina */
                    c->sta -= s->cfg.stamina_run;
                    c->run_ms = plat_time_ms();
                    send_sta(c);
                }
                /* le statistiche crescono con l'uso: camminare esercita agilita' e l'abilita' "walk" */
                c->st.steps++;
                if (skill_add(&c->walk_level, &c->walk_points, 1) > 0)
                    send_line(c, "SKILL walk %d %ld", c->walk_level, c->walk_points);
                if (s->cfg.agility_steps > 0 && c->st.steps % s->cfg.agility_steps == 0) {
                    c->st.agility++;
                    send_stats(c);
                }
            }
            c->want_dir = -1;
            {   /* l'agilita' accorcia l'attesa tra due passi; il resto frazionario si accumula */
                derived_stats d;
                stats_derive(&(stats){ c->st.strength, c->st.agility, c->st.dexterity, c->st.intellect, c->st.luck }, 100.0, &d);
                c->move_frac += s->cfg.move_ticks / (1.0 + d.move_speed_pct / 100.0) /
                                (running ? s->cfg.run_speed_pct / 100.0 : 1.0);
                c->cooldown = (int)c->move_frac;
                if (c->cooldown < 1) c->cooldown = 1;
                c->move_frac -= c->cooldown;
                if (c->move_frac < 0) c->move_frac = 0;
            }
        }
    }
    /* richieste di soccorso: chi diventa inabile chiede aiuto a tutti, chi si rialza lo annulla */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        int want = c->obj && c->incap && !c->dead;
        if (!c->obj || want == c->help_sent) continue;
        char line[80];
        if (want) snprintf(line, sizeof line, "HELP %d %s", c->obj, c->name);
        else snprintf(line, sizeof line, "HELPEND %d", c->obj);
        broadcast(s, NULL, line);
        c->help_sent = want;
    }
    mobs_tick(s);
    folk_tick(s);
    npcs_tick(s);
    if (s->ticks % 20 == 0) incap_tick(s);

    /* diff posizioni: copre passi, teletrasporti da script e spostamenti indiretti */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = &s->cl[i];
        int gx, gy;
        if (!c->obj || c->dead || lg_obj_pos(s->lw, c->obj, &gx, &gy) != 0) continue;
        if (gx != c->sent_x || gy != c->sent_y || c->dir != c->sent_dir) {
            char line[64];
            snprintf(line, sizeof line, "POS %d %d %d %d", c->obj, gx, gy, c->dir);
            c->sent_x = gx; c->sent_y = gy; c->sent_dir = c->dir;
            broadcast(s, NULL, line);
        }
    }
    /* messaggi dello script (animazioni, log) a tutti i client */
    const char *lg = script_log(s->sc);
    if (lg[0]) {
        char copy[1024];
        snprintf(copy, sizeof copy, "%s", lg);
        script_log_clear(s->sc);
        for (char *save, *l = strtok_r(copy, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
            char line[LINE_MAX_LEN];
            snprintf(line, sizeof line, "EV %s", l);
            broadcast(s, NULL, line);
        }
    }
    if (s->ticks % SAVE_EVERY_TICKS == 0)
        for (int i = 0; i < MAX_CLIENTS; i++) save_all(s, &s->cl[i]);

    /* orologio di gioco: ora reale, stagione agricola e meteo, uguali per tutti */
    int every = s->cfg.clock_s * 1000 / (s->cfg.tick_ms > 0 ? s->cfg.tick_ms : 50);
    if (every > 0 && s->ticks % (unsigned)every == 1) {
        int64_t now = plat_time_unix();
        season se = life_agri_season(now);
        weather w;
        if (s->cfg.weather_random) {
            if (now >= s->wx_next) {
                s->wx_cur = (int)weather_random_next((weather)s->wx_cur, (climate_zone)s->cfg.climate_zone, se, rnd(s));
                s->wx_next = now + (s->cfg.weather_change_s > 0 ? s->cfg.weather_change_s : 600);
            }
            w = (weather)s->wx_cur;
        } else {
            int code = s->cfg.weather_code;                /* finche' il servizio non risponde: il codice fisso */
            if (s->cfg.weather_http) {
                plat_mutex_lock(s->mx);
                if (s->wx_http_code >= 0) code = s->wx_http_code;
                plat_mutex_unlock(s->mx);
            }
            w = weather_for_zone(weather_from_wmo(code), (climate_zone)s->cfg.climate_zone, se);
        }
        char line[64];
        snprintf(line, sizeof line, "CLOCK %d %d %d", life_hour(now), (int)se, (int)w);
        broadcast(s, NULL, line);
        plants_tick(s);
        res_tick(s);
        if (s->cfg.drop_expire_s > 0 && db_ground_expire(s->db, now - s->cfg.drop_expire_s) > 0) {
            groundctx g = { s, NULL };                 /* i riquadri svuotati: si rimanda lo stato a tutti */
            for (int i = 0; i < MAX_CLIENTS; i++)
                if (s->cl[i].obj) { g.c = &s->cl[i]; send_line(g.c, "GROUNDRESET"); db_ground_counts(s->db, row_ground, &g); }
        }
    }
}

/* ---- ciclo ---- */
static int should_stop(server *s);

/* Thread del meteo reale: chiede il codice al servizio ogni weather_refresh_s, senza fermare il gioco. */
static void *weather_thread(void *arg)
{
    server *s = arg;
    char path[192];
    if (s->cfg.weather_path[0]) snprintf(path, sizeof path, "%s", s->cfg.weather_path);
    else wx_openmeteo_path(s->cfg.weather_lat, s->cfg.weather_lon, path, sizeof path);
    while (!should_stop(s)) {
        int code = wx_fetch_code(s->cfg.weather_host, s->cfg.weather_port, path, 5000);
        if (code >= 0) {
            plat_mutex_lock(s->mx);
            s->wx_http_code = code;
            plat_mutex_unlock(s->mx);
        }
        int wait_ms = (code >= 0 ? (s->cfg.weather_refresh_s > 0 ? s->cfg.weather_refresh_s : 900) : 60) * 1000;
        for (int t = 0; t < wait_ms && !should_stop(s); t += 100) plat_sleep_ms(100);
    }
    return NULL;
}

server *server_create(const server_config *cfg, char *err, size_t errn)
{
    server *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->cfg = *cfg;
    s->mx = plat_mutex_create();
    db_config dc = { cfg->db_host, cfg->db_socket, cfg->db_user, cfg->db_pass, cfg->db_name, cfg->db_port };
    s->db = db_open(&dc, err, errn);
    if (!s->db) goto fail;
    s->lw = lg_create(cfg->world_w, cfg->world_h);
    if (!s->lw) { snprintf(err, errn, "mondo non valido"); goto fail; }
    if (db_load_world(s->db, s->lw) < 0) { snprintf(err, errn, "database: %s", db_error(s->db)); goto fail; }
    folk_load(s);
    s->sc = script_create(s->lw);
    if (!s->sc || script_load(s->sc, cfg->script) != 0) {
        snprintf(err, errn, "script: %s", s->sc ? script_error(s->sc) : "creazione fallita");
        goto fail;
    }
    script_set_give_handler(s->sc, on_give, s);
    if (cfg->web_port > 0) {
        s->web = web_create(s, cfg->web_bind, cfg->web_port, &s->web_port, err, errn);
        if (!s->web) goto fail;
    }
    s->mail.use_command = cfg->mail_command;
    snprintf(s->mail.command, sizeof s->mail.command, "%s", cfg->mail_cmd);
    snprintf(s->mail.outbox, sizeof s->mail.outbox, "%s", cfg->mail_outbox);
    snprintf(s->mail.subject_prefix, sizeof s->mail.subject_prefix, "[altworld] ");
    s->rng = (unsigned)plat_time_ms() | 1u;
    s->wx_cur = (int)weather_random_next(WX_CLEAR, (climate_zone)cfg->climate_zone, life_agri_season(plat_time_unix()), rnd(s));
    {
        static db_plant pl[MAX_PLANTS];
        int np = db_plants_load(s->db, pl, MAX_PLANTS);
        for (int i = 0; i < np; i++) plant_add(s, &pl[i]);
    }
    res_load(s);
    s->nprop = db_properties_load(s->db, s->prop, MAX_PROPS);
    s->nsafe = db_safe_zones_load(s->db, s->safe, MAX_SAFE);
    if (s->nsafe < 0) s->nsafe = 0;
    if (s->nprop < 0) s->nprop = 0;
    s->npcell = db_property_cells_load(s->db, s->pcell, MAX_PCELLS);
    if (s->npcell < 0) s->npcell = 0;
    s->nspawn = db_spawns_load(s->db, s->spawn, MAX_SPAWNS);
    if (s->nspawn < 0) s->nspawn = 0;
    for (int i = 0; i < s->nspawn; i++)
        for (int k = 0; k < s->spawn[i].count; k++) mob_spawn_one(s, i);
    s->listener = plat_tcp_listen(cfg->port, &s->port);
    if (!s->listener) { snprintf(err, errn, "porta %d non disponibile", cfg->port); goto fail; }
    s->wx_http_code = -1;
    if (cfg->weather_http) s->wx_thread = plat_thread_create(weather_thread, s);
    return s;
fail:
    server_destroy(s);
    return NULL;
}

int server_port(const server *s) { return s->port; }
int server_web_port(const server *s) { return s->web_port; }

void server_stop(server *s)
{
    plat_mutex_lock(s->mx);
    s->stop = 1;
    plat_mutex_unlock(s->mx);
}

static int should_stop(server *s)
{
    plat_mutex_lock(s->mx);
    int v = s->stop;
    plat_mutex_unlock(s->mx);
    return v;
}

void server_run(server *s)
{
    db_thread_init();
    uint64_t next_tick = plat_time_ms() + (uint64_t)s->cfg.tick_ms;
    while (!should_stop(s)) {
        plat_sock *socks[MAX_CLIENTS + 1];
        int idx[MAX_CLIENTS + 1], ready[MAX_CLIENTS + 1], n = 0;
        socks[n] = s->listener; idx[n++] = -1;
        for (int i = 0; i < MAX_CLIENTS; i++)
            if (s->cl[i].sock) { socks[n] = s->cl[i].sock; idx[n++] = i; }

        uint64_t now = plat_time_ms();
        int wait = next_tick > now ? (int)(next_tick - now) : 0;
        if (wait > 20) wait = 20;                       /* reattivita' allo stop */
        plat_tcp_wait(socks, n, wait, ready);

        for (int k = 0; k < n; k++) {
            if (!ready[k]) continue;
            if (idx[k] < 0) {
                plat_sock *ns;
                while ((ns = plat_tcp_accept(s->listener)) != NULL) {
                    int slot = -1;
                    for (int i = 0; i < MAX_CLIENTS; i++) if (!s->cl[i].sock) { slot = i; break; }
                    if (slot < 0) { plat_tcp_close(ns); continue; }
                    memset(&s->cl[slot], 0, sizeof s->cl[slot]);
                    s->cl[slot].sock = ns;
                    s->cl[slot].want_dir = -1;
                }
            } else {
                read_client(s, &s->cl[idx[k]]);
            }
        }
        if (s->web) web_poll(s->web);
        if (plat_time_ms() >= next_tick) {
            tick(s);
            next_tick += (uint64_t)s->cfg.tick_ms;
        }
        for (int i = 0; i < MAX_CLIENTS; i++)
            if (s->cl[i].sock && s->cl[i].dead) srv_drop_client(s, &s->cl[i]);
    }
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (s->cl[i].sock) srv_drop_client(s, &s->cl[i]);
    db_thread_end();
}

void server_destroy(server *s)
{
    if (!s) return;
    if (s->wx_thread) {
        server_stop(s);
        plat_thread_join(s->wx_thread);
    }
    if (s->web) web_destroy(s->web);
    if (s->listener) plat_tcp_close(s->listener);
    if (s->sc) script_destroy(s->sc);
    if (s->lw) lg_destroy(s->lw);
    if (s->db) db_close(s->db);
    if (s->mx) plat_mutex_destroy(s->mx);
    free(s);
}
