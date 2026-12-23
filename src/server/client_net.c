#define _POSIX_C_SOURCE 200809L
#include "client_net.h"
#include "../rules/rules.h"
#include "../rules/life.h"
#include "../platform/platform.h"
#define AUTH_KEY_HEX_LEN 64

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE 256
#define EVQ  32

struct cnet {
    plat_sock *sock;
    char       rbuf[LINE];
    int        rlen;
    int        self;
    int        closed;
    cn_actor   actors[CN_MAX_ACTORS];
    char       ev[EVQ][LINE];
    int        evhead, evcount;
    char       lasterr[96];
    int        have_stats;
    int        stat[5];
    long       steps;
    struct { char name[24]; int level; long points; } skill[8];
    int        nskill;
    int        have_clock, clk[3];
    struct { char name[32]; long qty; } inv[32];
    int        ninv;
    cn_item    items[64];
    int        nitems;
    int        inv_ready;
    struct { int x1, y1, x2, y2; } safe[32];
    int        nsafe;
    long       mark_s;
    uint64_t   mark_at;
    double     arms[2];
    int        have_arms;
    cn_cgem    cgems[16];
    int        ncgems, cgem_staging;
    int        ok_id, ok_level;
    int        ok_flag;
    double     hp, maxhp;
    double     sta, stamax;
    int        have_sta;
    int        have_hp, incap, dead_flag;
    int        auto_vote, votes_sent;
    unsigned   rng;
    char       seen[16][48];
    int        nseen;
    char       okmsg[64];
    struct { int used, gx, gy, stage; char species[24]; } plants[CN_MAX_PLANTS];
    cn_res     res[CN_MAX_RES];
    struct { int gx, gy, n; } ground[CN_MAX_GROUND];
    cn_prop    props[16];
    int        nprops, props_staging, props_ready;
    cn_npc     npcs[8];
    int        nnpcs, npcs_staging, npcs_ready;
    struct { char stat[16]; int amount; } buffs[6];
    char       dot[16];
    double     load[3];
    int        have_load;
    int        bag[5];      /* livello migliore, posti usati, capacita', slot pietre, borse indossate */
    double     bag_red;
    int        staging;     /* tra una INV e la INVEND l'elenco viene ricostruito */
    int        swing[16][2];  /* colpi visti (SWING oggetto direzione), coda circolare */
    int        swing_r, swing_w;
    int        work[16][3];   /* lavori visti (WORKANIM oggetto tipo direzione) */
    int        work_r, work_w;
    char       notice[8][80];  /* avvisi per il registro, coda circolare */
    int        notice_r, notice_w;
    char       talk_who[24], talk_text[160];   /* dialogo con un NPG del paese: TALK, OFFER..., TALKEND */
    char       talk_cmd[CN_TALK_MAX][48], talk_label[CN_TALK_MAX][32];
    int        ntalk, talk_ready, resting;
};

static cn_actor *slot_for(cnet *c, int id)
{
    cn_actor *free_slot = NULL;
    for (int i = 0; i < CN_MAX_ACTORS; i++) {
        if (c->actors[i].used && c->actors[i].id == id) return &c->actors[i];
        if (!c->actors[i].used && !free_slot) free_slot = &c->actors[i];
    }
    return free_slot;
}

static void handle(cnet *c, char *line)
{
    int id, x, y, d, k2;
    char name[32];
    cn_actor *a;
    if (sscanf(line, "WELCOME %d %d %d %d", &id, &x, &y, &d) == 4) {
        c->self = id;
        if ((a = slot_for(c, id))) { *a = (cn_actor){ 1, id, x, y, d, "", 0, { 0 }, 0, 0 }; }
    } else if (sscanf(line, "ADD %d %31s %d %d %d", &id, name, &x, &y, &d) == 5) {
        if ((a = slot_for(c, id))) { *a = (cn_actor){ 1, id, x, y, d, "", 0, { 0 }, 0, 0 }; snprintf(a->name, sizeof a->name, "%s", name); }
    } else if (sscanf(line, "POS %d %d %d %d", &id, &x, &y, &d) == 4) {
        if ((a = slot_for(c, id)) && a->used) { a->gx = x; a->gy = y; a->dir = d; }
    } else if (sscanf(line, "STATS %d %d %d %d %d %ld", &c->stat[0], &c->stat[1], &c->stat[2],
                      &c->stat[3], &c->stat[4], &c->steps) == 6) {
        c->have_stats = 1;
    } else if (strncmp(line, "SKILL ", 6) == 0) {
        char nm[24]; int lv; long pt;
        if (sscanf(line, "SKILL %23s %d %ld", nm, &lv, &pt) == 3) {
            int i;
            for (i = 0; i < c->nskill; i++) if (!strcmp(c->skill[i].name, nm)) break;
            if (i == c->nskill && c->nskill < 8) c->nskill++;
            if (i < 8) { snprintf(c->skill[i].name, sizeof c->skill[i].name, "%s", nm); c->skill[i].level = lv; c->skill[i].points = pt; }
        }
    } else if (sscanf(line, "CLOCK %d %d %d", &c->clk[0], &c->clk[1], &c->clk[2]) == 3) {
        c->have_clock = 1;
    } else if (sscanf(line, "DEL %d", &id) == 1) {
        if ((a = slot_for(c, id))) a->used = 0;
    } else if (strncmp(line, "EV ", 3) == 0) {
        if (c->nseen == 16) { memmove(c->seen[0], c->seen[1], 15 * 48); c->nseen = 15; }
        snprintf(c->seen[c->nseen++], 48, "%s", line + 3);
        if (c->evcount < EVQ) {
            int i = (c->evhead + c->evcount++) % EVQ;
            snprintf(c->ev[i], LINE, "%s", line + 3);
        }
    } else if (sscanf(line, "STA %lf %lf", &c->sta, &c->stamax) == 2) {
        c->have_sta = 1;
    } else if (sscanf(line, "HP %lf %lf", &c->hp, &c->maxhp) == 2) {
        c->have_hp = 1;
    } else if (strncmp(line, "TALK ", 5) == 0) {
        const char *sp = strchr(line + 5, ' ');
        size_t wl = sp ? (size_t)(sp - (line + 5)) : strlen(line + 5);
        snprintf(c->talk_who, sizeof c->talk_who, "%.*s", (int)(wl < 23 ? wl : 23), line + 5);
        snprintf(c->talk_text, sizeof c->talk_text, "%s", sp ? sp + 1 : "");
        c->ntalk = 0; c->talk_ready = 0;
    } else if (strncmp(line, "OFFER ", 6) == 0) {
        const char *bar = strchr(line + 6, '|');
        if (bar && c->ntalk < CN_TALK_MAX) {
            snprintf(c->talk_cmd[c->ntalk], 48, "%.*s", (int)(bar - (line + 6)) < 47 ? (int)(bar - (line + 6)) : 47, line + 6);
            snprintf(c->talk_label[c->ntalk], 32, "%s", bar + 1);
            c->ntalk++;
        }
    } else if (strcmp(line, "TALKEND") == 0) {
        c->talk_ready = 1;
    } else if (sscanf(line, "STATE rest %d", &c->resting) == 1) {
    } else if (strncmp(line, "STATE incap", 11) == 0) {
        c->incap = 1;
    } else if (sscanf(line, "STATE mark %ld", &c->mark_s) == 1) {
        c->mark_at = plat_time_ms();
    } else if (strncmp(line, "SAFE ", 5) == 0) {
        if (c->nsafe < 32 && sscanf(line, "SAFE %d %d %d %d", &c->safe[c->nsafe].x1, &c->safe[c->nsafe].y1,
                                    &c->safe[c->nsafe].x2, &c->safe[c->nsafe].y2) == 4) c->nsafe++;
    } else if (strncmp(line, "STATE alive", 11) == 0) {
        c->incap = 0;
    } else if (strncmp(line, "STATE dead", 10) == 0) {
        c->dead_flag = 1;
    } else if (sscanf(line, "VOTE %d", &id) == 1) {
        if (c->auto_vote) {
            char b[48];
            c->rng = c->rng * 1664525u + 1013904223u;
            int n = snprintf(b, sizeof b, "VOTE %d %u\n", id, (c->rng >> 16) & 7u);
            if (plat_tcp_send(c->sock, b, (size_t)n) == 0) c->votes_sent++;
        }
    } else if (strncmp(line, "INV ", 4) == 0) {
        char nm[32]; long q;
        if (!c->staging) { c->ninv = 0; c->nitems = 0; c->inv_ready = 0; c->staging = 1; }
        if (sscanf(line, "INV %31s %ld", nm, &q) == 2 && c->ninv < 32) {
            snprintf(c->inv[c->ninv].name, 32, "%s", nm); c->inv[c->ninv++].qty = q;
        }
    } else if (strncmp(line, "ITEM ", 5) == 0) {
        cn_item it;
        if (!c->staging) { c->ninv = 0; c->nitems = 0; c->inv_ready = 0; c->staging = 1; }
        memset(&it, 0, sizeof it);
        if (sscanf(line, "ITEM %d %15s %23s %d", &it.id, it.kind, it.material, &it.level) == 4 && c->nitems < 64)
            c->items[c->nitems++] = it;
    } else if (strncmp(line, "BUFF ", 5) == 0) {
        char st[16]; int amt, secs, k, f = -1;
        if (sscanf(line, "BUFF %15s %d %d", st, &amt, &secs) == 3) {
            for (k = 0; k < 6; k++) {
                if (!strcmp(c->buffs[k].stat, st)) break;
                if (!c->buffs[k].stat[0] && f < 0) f = k;
            }
            if (k == 6) k = f;
            if (k >= 0) { snprintf(c->buffs[k].stat, 16, "%s", st); c->buffs[k].amount = amt; }
        }
    } else if (strncmp(line, "BUFFEND ", 8) == 0) {
        for (int k = 0; k < 6; k++) if (!strcmp(c->buffs[k].stat, line + 8)) c->buffs[k].stat[0] = 0;
    } else if (strncmp(line, "DOT ", 4) == 0) {
        sscanf(line, "DOT %15s", c->dot);
    } else if (strncmp(line, "DOTEND", 6) == 0) {
        c->dot[0] = 0;
    } else if (sscanf(line, "EQUIPPED %d", &id) == 1) {
        for (int i = 0; i < c->nitems; i++) if (c->items[i].id == id) c->items[i].equipped = 1;
    } else if (!strncmp(line, "HELP ", 5) && sscanf(line + 5, "%d %31s", &id, name) == 2) {
        cn_actor *a = slot_for(c, id);
        if (a && a->used) a->help = 1;
        if (id != c->self && c->notice_w - c->notice_r < 8)
            snprintf(c->notice[c->notice_w++ & 7], 80, "%s chiede soccorso!", name);
    } else if (sscanf(line, "HELPEND %d", &id) == 1) {
        cn_actor *a = slot_for(c, id);
        if (a && a->used) a->help = 0;
    } else if (sscanf(line, "WORKANIM %d %d %d", &id, &k2, &d) == 3) {
        if (c->work_w - c->work_r < 16) {
            int *w = c->work[c->work_w & 15];
            w[0] = id; w[1] = k2; w[2] = d;
            c->work_w++;
        }
    } else if (sscanf(line, "SWING %d %d", &id, &d) == 2) {
        if (c->swing_w - c->swing_r < 16) { c->swing[c->swing_w & 15][0] = id; c->swing[c->swing_w & 15][1] = d; c->swing_w++; }
        if ((a = slot_for(c, id)) && a->used && d >= 0 && d < 4) a->dir = d;
    } else if (sscanf(line, "GEARMAT %d", &id) == 1 && !strncmp(line, "GEARMAT ", 8)) {
        if ((a = slot_for(c, id)) && a->used) {
            char *p = strchr(line + 8, ' ');
            for (int k = 0; k < 8; k++) {
                char m[24] = "";
                int used = 0;
                if (!p || sscanf(p, " %23s%n", m, &used) != 1) break;
                p += used;
                int mi = material_parse(m);
                a->gear_mat[k] = (unsigned char)(mi >= 0 ? mi + 1 : 0);
            }
        }
    } else if (sscanf(line, "WEAPON %d %31s", &id, name) == 2) {
        if ((a = slot_for(c, id)) && a->used) a->weapon = item_kind_parse(name) + 1;
    } else if (sscanf(line, "GEAR %d %d", &id, &x) == 2) {
        if ((a = slot_for(c, id)) && a->used) a->gear = x;
    } else if (sscanf(line, "ARMS %lf %lf", &c->arms[0], &c->arms[1]) == 2) {
        c->have_arms = 1;
    } else if (sscanf(line, "LOAD %lf %lf %lf", &c->load[0], &c->load[1], &c->load[2]) == 3) {
        c->have_load = 1;
    } else if (strncmp(line, "GEM ", 4) == 0) {
        char g[16]; int slot;
        if (sscanf(line, "GEM %d %d %15s", &id, &slot, g) == 3)
            for (int i = 0; i < c->nitems; i++)
                if (c->items[i].id == id && c->items[i].ngems < 10)
                    snprintf(c->items[i].gem[c->items[i].ngems++], 16, "%s", g);
    } else if (sscanf(line, "BAG %d %d %d %lf %d", &c->bag[0], &c->bag[1], &c->bag[2], &c->bag_red, &c->bag[3]) == 5) {
        /* riepilogo della borsa (in fondo, se c'e', il numero di borse indossate) */
        double r; int a, b, cc, d;
        if (sscanf(line, "BAG %d %d %d %lf %d %d", &a, &b, &cc, &r, &d, &c->bag[4]) != 6) c->bag[4] = c->bag[0] > 0;
    } else if (strncmp(line, "PLANT ", 6) == 0) {
        char sp[24]; int st;
        if (sscanf(line, "PLANT %d %d %23s %d", &x, &y, sp, &st) == 4) {
            int k, f = -1;
            for (k = 0; k < CN_MAX_PLANTS; k++) {
                if (c->plants[k].used && c->plants[k].gx == x && c->plants[k].gy == y) break;
                if (!c->plants[k].used && f < 0) f = k;
            }
            if (k == CN_MAX_PLANTS) k = f;
            if (k >= 0) {
                c->plants[k].used = 1; c->plants[k].gx = x; c->plants[k].gy = y; c->plants[k].stage = st;
                snprintf(c->plants[k].species, sizeof c->plants[k].species, "%s", sp);
            }
        }
    } else if (sscanf(line, "GROUND %d %d %d", &x, &y, &d) == 3) {
        int k, f = -1;
        for (k = 0; k < CN_MAX_GROUND; k++) {
            if (c->ground[k].n && c->ground[k].gx == x && c->ground[k].gy == y) break;
            if (!c->ground[k].n && f < 0) f = k;
        }
        if (k == CN_MAX_GROUND) k = f;
        if (k >= 0) { c->ground[k].gx = x; c->ground[k].gy = y; c->ground[k].n = d; }
    } else if (strncmp(line, "GROUNDRESET", 11) == 0) {
        memset(c->ground, 0, sizeof c->ground);
    } else if (strncmp(line, "RES ", 4) == 0) {
        cn_res r;
        memset(&r, 0, sizeof r);
        if (sscanf(line, "RES %d %d %15s %d %d", &r.gx, &r.gy, r.kind, &r.stage, &r.present) == 5) {
            int k, f = -1;
            for (k = 0; k < CN_MAX_RES; k++) {
                if (c->res[k].kind[0] && c->res[k].gx == r.gx && c->res[k].gy == r.gy) break;
                if (!c->res[k].kind[0] && f < 0) f = k;
            }
            if (k == CN_MAX_RES) k = f;
            if (k >= 0) c->res[k] = r;
        }
    } else if (sscanf(line, "UNPLANT %d %d", &x, &y) == 2) {
        for (int k = 0; k < CN_MAX_PLANTS; k++)
            if (c->plants[k].used && c->plants[k].gx == x && c->plants[k].gy == y) c->plants[k].used = 0;
    } else if (strncmp(line, "PROP ", 5) == 0) {
        cn_prop p;
        memset(&p, 0, sizeof p);
        if (!c->props_staging) { c->nprops = 0; c->props_ready = 0; c->props_staging = 1; }
        if (sscanf(line, "PROP %d %23s %d %d %d %ld %ld", &p.id, p.name, &p.mine, &p.has_key, &p.guardian_npc,
                   &p.guardian_hp, &p.guardian_shield) == 7 && c->nprops < 16)
            c->props[c->nprops++] = p;
    } else if (strncmp(line, "PROPEND", 7) == 0) {
        if (!c->props_staging) c->nprops = 0;
        c->props_staging = 0;
        c->props_ready = 1;
    } else if (strncmp(line, "NPC ", 4) == 0) {
        cn_npc n;
        memset(&n, 0, sizeof n);
        if (!c->npcs_staging) { c->nnpcs = 0; c->npcs_ready = 0; c->npcs_staging = 1; }
        if (sscanf(line, "NPC %d %d %23s %11s %lf %d %d %d %lf %lf %lf %7s", &n.id, &n.obj, n.name, n.type, &n.loyalty,
                   &n.companion, &n.care, &n.follow, &n.hp, &n.resistance, &n.agility, n.task) >= 8 && c->nnpcs < 8)
            c->npcs[c->nnpcs++] = n;
    } else if (strncmp(line, "NPCEND", 6) == 0) {
        if (!c->npcs_staging) c->nnpcs = 0;
        c->npcs_staging = 0;
        c->npcs_ready = 1;
    } else if (strncmp(line, "CGEM ", 5) == 0) {
        cn_cgem g;
        if (!c->cgem_staging) { c->ncgems = 0; c->cgem_staging = 1; }
        if (sscanf(line, "CGEM %d %d %24s %d", &g.id, &g.gems, g.name, &g.points) == 4 && c->ncgems < 16) {
            if (!strcmp(g.name, "-")) g.name[0] = 0;
            c->cgems[c->ncgems++] = g;
        }
    } else if (strncmp(line, "INVEND", 6) == 0) {
        if (!c->cgem_staging) c->ncgems = 0;
        c->cgem_staging = 0;
        if (!c->staging) { c->ninv = 0; c->nitems = 0; }
        c->staging = 0;
        c->inv_ready = 1;
    } else if (sscanf(line, "OK CRAFT %d", &id) == 1) {
        c->ok_flag = 1; c->ok_id = id; c->ok_level = 1;
    } else if (sscanf(line, "OK FUSE %d %d", &id, &x) == 2) {
        c->ok_flag = 1; c->ok_id = id; c->ok_level = x;
    } else if (sscanf(line, "OK SOCKET %d %d", &id, &x) == 2) {
        c->ok_flag = 1; c->ok_id = id; c->ok_level = x;
        snprintf(c->okmsg, sizeof c->okmsg, "%s", line + 3);
    } else if (strncmp(line, "OK ", 3) == 0) {
        if (strncmp(line, "OK REGISTER", 11) && strncmp(line, "OK RESETREQ", 11) && strncmp(line, "OK RESETDO", 10)) c->ok_flag = 1;
        snprintf(c->okmsg, sizeof c->okmsg, "%s", line + 3);
    } else if (strncmp(line, "ERR ", 4) == 0) {
        snprintf(c->lasterr, sizeof c->lasterr, "%s", line + 4);
    }
}

int cn_pump(cnet *c, int timeout_ms)
{
    if (c->closed) return -1;
    int ready;
    plat_sock *s = c->sock;
    plat_tcp_wait(&s, 1, timeout_ms, &ready);
    char tmp[256];
    for (;;) {
        int n = plat_tcp_recv(c->sock, tmp, sizeof tmp);
        if (n < 0) { c->closed = 1; return -1; }
        if (n == 0) break;
        for (int i = 0; i < n; i++) {
            if (tmp[i] == '\n') {
                c->rbuf[c->rlen] = 0;
                handle(c, c->rbuf);
                c->rlen = 0;
            } else if (c->rlen < LINE - 1) {
                c->rbuf[c->rlen++] = tmp[i];
            }
        }
    }
    return 0;
}

static void send_cmd(cnet *c, const char *fmt, int v)
{
    char b[48];
    int n = snprintf(b, sizeof b, fmt, v);
    if (!c->closed && plat_tcp_send(c->sock, b, (size_t)n) != 0) c->closed = 1;
}

cnet *cn_open(const char *host, int port, char *err, size_t errn)
{
    cnet *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->sock = plat_tcp_connect(host, port);
    if (!c->sock) { snprintf(err, errn, "connessione a %s:%d fallita", host, port); free(c); return NULL; }
    return c;
}

/* Attende la risposta alla richiesta: OK <tag> oppure ERR, oppure WELCOME per il login. */
static int wait_reply(cnet *c, const char *tag, int ms, char *err, size_t errn)
{
    for (int waited = 0; waited < ms; waited += 20) {
        if (cn_pump(c, 20) < 0) { snprintf(err, errn, "connessione chiusa dal server"); return -1; }
        if (c->lasterr[0]) { snprintf(err, errn, "%s", c->lasterr); c->lasterr[0] = 0; return -1; }
        if (tag && !strcmp(tag, "WELCOME") ? c->self != 0 : (tag && !strcmp(c->okmsg, tag))) return 0;
    }
    snprintf(err, errn, "nessuna risposta dal server");
    return -1;
}

int cn_register(cnet *c, const char *user, const char *pw, const char *email, const char *key, char *err, size_t errn)
{
    char b[300];
    int n = snprintf(b, sizeof b, "REGISTER %s %s %s %s\n", user, pw, email, key);
    c->okmsg[0] = 0;
    if (n <= 0 || n >= (int)sizeof b || plat_tcp_send(c->sock, b, (size_t)n) != 0) { snprintf(err, errn, "invio fallito"); return -1; }
    return wait_reply(c, "REGISTER", 5000, err, errn);
}

int cn_login(cnet *c, const char *user, const char *pw, char *err, size_t errn)
{
    char b[200];
    int n = snprintf(b, sizeof b, "LOGIN %s %s\n", user, pw);
    if (n <= 0 || n >= (int)sizeof b || plat_tcp_send(c->sock, b, (size_t)n) != 0) { snprintf(err, errn, "invio fallito"); return -1; }
    return wait_reply(c, "WELCOME", 5000, err, errn);
}

int cn_reset_request(cnet *c, const char *user, const char *key, char *err, size_t errn)
{
    char b[200];
    int n = snprintf(b, sizeof b, "RESETREQ %s %s\n", user, key);
    c->okmsg[0] = 0;
    if (n <= 0 || n >= (int)sizeof b || plat_tcp_send(c->sock, b, (size_t)n) != 0) { snprintf(err, errn, "invio fallito"); return -1; }
    return wait_reply(c, "RESETREQ", 5000, err, errn);
}

int cn_reset_confirm(cnet *c, const char *user, const char *code, const char *newpw, const char *key, char *err, size_t errn)
{
    char b[300];
    int n = snprintf(b, sizeof b, "RESETDO %s %s %s %s\n", user, code, newpw, key);
    c->okmsg[0] = 0;
    if (n <= 0 || n >= (int)sizeof b || plat_tcp_send(c->sock, b, (size_t)n) != 0) { snprintf(err, errn, "invio fallito"); return -1; }
    return wait_reply(c, "RESETDO", 5000, err, errn);
}

cnet *cn_connect(const char *host, int port, const char *name, char *err, size_t errn)
{
    char pw[80], email[100], key[AUTH_KEY_HEX_LEN + 1];
    snprintf(pw, sizeof pw, "pw-test-%s", name);
    snprintf(email, sizeof email, "%s@example.invalid", name);
    memset(key, 'a', 64); key[64] = 0;
    cnet *c = cn_open(host, port, err, errn);
    if (!c) return NULL;
    if (cn_login(c, name, pw, err, errn) != 0) {
        /* utente nuovo (o nome non valido): registrazione e nuovo accesso */
        if (strstr(err, "gia'")) { cn_close(c); return NULL; }
        if (cn_register(c, name, pw, email, key, err, errn) != 0 || cn_login(c, name, pw, err, errn) != 0) {
            cn_close(c);
            return NULL;
        }
    }
    return c;
}

void cn_close(cnet *c)
{
    if (!c) return;
    if (!c->closed) plat_tcp_send(c->sock, "QUIT\n", 5);
    plat_tcp_close(c->sock);
    free(c);
}

void cn_move(cnet *c, int dir)   { send_cmd(c, "MOVE %d\n", dir); }
void cn_move_run(cnet *c, int dir, int run) { if (run) send_cmd(c, "MOVE %d 1\n", dir); else cn_move(c, dir); }
void cn_action(cnet *c, int dir) { send_cmd(c, "ACTION %d\n", dir); }
int  cn_self(const cnet *c)      { return c->self; }

const cn_actor *cn_actor_by_id(const cnet *c, int id)
{
    for (int i = 0; i < CN_MAX_ACTORS; i++)
        if (c->actors[i].used && c->actors[i].id == id) return &c->actors[i];
    return NULL;
}

const cn_actor *cn_actor_at(const cnet *c, int i)
{
    return i >= 0 && i < CN_MAX_ACTORS && c->actors[i].used ? &c->actors[i] : NULL;
}

int cn_inv_count(const cnet *c) { return c->ninv; }

const cn_cgem *cn_cgem_by_id(const cnet *c, int id)
{
    for (int i = 0; i < c->ncgems; i++) if (c->cgems[i].id == id) return &c->cgems[i];
    return NULL;
}
const char *cn_inv_at(const cnet *c, int i, long *qty)
{
    if (i < 0 || i >= c->ninv) return NULL;
    if (qty) *qty = c->inv[i].qty;
    return c->inv[i].name;
}

int cn_actor_count(const cnet *c)
{
    int n = 0;
    for (int i = 0; i < CN_MAX_ACTORS; i++) n += c->actors[i].used;
    return n;
}

int cn_pop_event(cnet *c, char *buf, size_t n)
{
    if (!c->evcount) return 0;
    snprintf(buf, n, "%s", c->ev[c->evhead]);
    c->evhead = (c->evhead + 1) % EVQ;
    c->evcount--;
    return 1;
}

int cn_stats(const cnet *c, int *str, int *agi, int *dex, int *intel, int *luck, long *steps)
{
    if (!c->have_stats) return -1;
    *str = c->stat[0]; *agi = c->stat[1]; *dex = c->stat[2]; *intel = c->stat[3]; *luck = c->stat[4];
    *steps = c->steps;
    return 0;
}

int cn_skill(const cnet *c, const char *name, int *level, long *points)
{
    for (int i = 0; i < c->nskill; i++)
        if (!strcmp(c->skill[i].name, name)) { *level = c->skill[i].level; *points = c->skill[i].points; return 0; }
    return -1;
}

int cn_clock(const cnet *c, int *hour, int *season, int *weather)
{
    if (!c->have_clock) return -1;
    *hour = c->clk[0]; *season = c->clk[1]; *weather = c->clk[2];
    return 0;
}

void cn_request_inventory(cnet *c) { c->inv_ready = 0; if (plat_tcp_send(c->sock, "INV\n", 4) != 0) c->closed = 1; }

void cn_craft(cnet *c, const char *kind, const char *material)
{
    char b[96];
    int n = snprintf(b, sizeof b, "CRAFT %s %s\n", kind, material);
    if (plat_tcp_send(c->sock, b, (size_t)n) != 0) c->closed = 1;
}

void cn_send(cnet *c, const char *line)
{
    char b[LINE + 2];
    int n = snprintf(b, sizeof b, "%s\n", line);
    if (n <= 0 || n >= (int)sizeof b) return;
    if (!c->closed && plat_tcp_send(c->sock, b, (size_t)n) != 0) c->closed = 1;
}

int cn_plant_at(const cnet *c, int gx, int gy, char *species, size_t n, int *stage)
{
    for (int k = 0; k < CN_MAX_PLANTS; k++)
        if (c->plants[k].used && c->plants[k].gx == gx && c->plants[k].gy == gy) {
            if (species) snprintf(species, n, "%s", c->plants[k].species);
            if (stage) *stage = c->plants[k].stage;
            return 0;
        }
    return -1;
}

int cn_buff(const cnet *c, const char *stat)
{
    for (int k = 0; k < 6; k++) if (c->buffs[k].stat[0] && !strcmp(c->buffs[k].stat, stat)) return c->buffs[k].amount;
    return 0;
}

const char *cn_dot(const cnet *c) { return c->dot; }

int cn_load(const cnet *c, double *weight, double *capacity, double *bonus_pct)
{
    if (!c->have_load) return -1;
    if (weight) *weight = c->load[0];
    if (capacity) *capacity = c->load[1];
    if (bonus_pct) *bonus_pct = c->load[2];
    return 0;
}

int cn_ground_at(const cnet *c, int gx, int gy)
{
    for (int k = 0; k < CN_MAX_GROUND; k++)
        if (c->ground[k].n && c->ground[k].gx == gx && c->ground[k].gy == gy) return c->ground[k].n;
    return 0;
}

const cn_res *cn_res_at(const cnet *c, int gx, int gy)
{
    for (int k = 0; k < CN_MAX_RES; k++)
        if (c->res[k].kind[0] && c->res[k].gx == gx && c->res[k].gy == gy) return &c->res[k];
    return NULL;
}

void cn_request_props(cnet *c) { c->props_ready = 0; cn_send(c, "PROPS"); }
int  cn_props_ready(const cnet *c) { return c->props_ready; }
int  cn_prop_count(const cnet *c) { return c->nprops; }
const cn_prop *cn_prop_at(const cnet *c, int i) { return i >= 0 && i < c->nprops ? &c->props[i] : NULL; }

void cn_request_npcs(cnet *c) { c->npcs_ready = 0; cn_send(c, "NPCS"); }
int  cn_npcs_ready(const cnet *c) { return c->npcs_ready; }
int  cn_npc_count(const cnet *c) { return c->nnpcs; }
const cn_npc *cn_npc_at(const cnet *c, int i) { return i >= 0 && i < c->nnpcs ? &c->npcs[i] : NULL; }

const char *cn_last_ok_text(const cnet *c) { return c->ok_flag ? c->okmsg : ""; }

int cn_bag(const cnet *c, int *level, int *items, int *capacity, double *weight_red, int *stone_slots)
{
    if (level) *level = c->bag[0];
    if (items) *items = c->bag[1];
    if (capacity) *capacity = c->bag[2];
    if (weight_red) *weight_red = c->bag_red;
    if (stone_slots) *stone_slots = c->bag[3];
    return c->bag[2] > 0 ? 0 : -1;
}

int cn_bags_worn(const cnet *c) { return c->bag[4]; }

void cn_fuse(cnet *c, int a, int b)
{
    char t[64];
    int n = snprintf(t, sizeof t, "FUSE %d %d\n", a, b);
    if (plat_tcp_send(c->sock, t, (size_t)n) != 0) c->closed = 1;
}

long cn_inv_qty(const cnet *c, const char *item)
{
    for (int i = 0; i < c->ninv; i++) if (!strcmp(c->inv[i].name, item)) return c->inv[i].qty;
    return 0;
}

int cn_item_count(const cnet *c) { return c->nitems; }
const cn_item *cn_item_at(const cnet *c, int i) { return i >= 0 && i < c->nitems ? &c->items[i] : NULL; }
const char *cn_last_error(const cnet *c) { return c->lasterr; }
int cn_inventory_ready(const cnet *c) { return c->inv_ready; }

int cn_last_ok(const cnet *c, int *id, int *level)
{
    if (!c->ok_flag) return 0;
    if (id) *id = c->ok_id;
    if (level) *level = c->ok_level;
    return 1;
}

void cn_clear_reply(cnet *c) { c->ok_flag = 0; c->lasterr[0] = 0; c->okmsg[0] = 0; }

int cn_stamina(const cnet *c, double *cur, double *max)
{
    if (!c->have_sta) return -1;
    *cur = c->sta; *max = c->stamax;
    return 0;
}

int cn_hp(const cnet *c, double *cur, double *max)
{
    if (!c->have_hp) return -1;
    *cur = c->hp; *max = c->maxhp;
    return 0;
}

int  cn_incapacitated(const cnet *c) { return c->incap; }
int  cn_dead(const cnet *c) { return c->dead_flag; }
void cn_set_auto_vote(cnet *c, int on) { c->auto_vote = on; c->rng = (unsigned)(size_t)c | 1u; }
int  cn_votes_sent(const cnet *c) { return c->votes_sent; }

int cn_event_seen(cnet *c, const char *prefix)
{
    int n = 0;
    size_t l = strlen(prefix);
    for (int i = 0; i < c->nseen; i++) if (strncmp(c->seen[i], prefix, l) == 0) n++;
    return n;
}

int cn_talk_take(cnet *c, char *who, size_t wn, char *text, size_t tn, char (*cmd)[48], char (*label)[32], int max)
{
    if (!c->talk_ready) return -1;
    c->talk_ready = 0;
    snprintf(who, wn, "%s", c->talk_who);
    snprintf(text, tn, "%s", c->talk_text);
    int n = c->ntalk < max ? c->ntalk : max;
    for (int i = 0; i < n; i++) { memcpy(cmd[i], c->talk_cmd[i], 48); memcpy(label[i], c->talk_label[i], 32); }
    return n;
}

int cn_resting(const cnet *c) { return c->resting; }

int cn_event_seen_end(cnet *c, const char *prefix, const char *suffix)
{
    int n = 0;
    size_t l = strlen(prefix), sl = strlen(suffix);
    for (int i = 0; i < c->nseen; i++) {
        size_t el = strlen(c->seen[i]);
        if (strncmp(c->seen[i], prefix, l) == 0 && el >= sl && strcmp(c->seen[i] + el - sl, suffix) == 0) n++;
    }
    return n;
}

int cn_entry_command(const cnet *c, int entry, int facing, char *out, size_t n)
{
    if (entry < 0) return 0;
    if (entry < c->ninv) {
        const char *it = c->inv[entry].name;
        if (!strncmp(it, "seed_", 5)) { snprintf(out, n, "SOW %d %s", facing, it + 5); return 1; }
        if (!strcmp(it, "bandage")) { snprintf(out, n, "RESCUE %d", facing); return 1; }
        if (!strcmp(it, "rescue_stone")) { snprintf(out, n, "USE rescue_stone"); return 1; }
        if (consumable_find(it)) { snprintf(out, n, "USE %s", it); return 1; }
        if (!strncmp(it, "rawgem_big_", 11)) {
            int cnt;
            const gem_info *g = gem_list(&cnt);
            for (int i = 0; i < cnt; i++) {
                const char *src = rare_gem_source(g[i].name);
                if (src && !strcmp(src, it + 11)) { snprintf(out, n, "CUTGEM %s", g[i].name); return 1; }
            }
            return 0;
        }
        if (!strncmp(it, "rawgem_", 7)) { snprintf(out, n, "CUTGEM %s", it + 7); return 1; }
        return 0;
    }
    entry -= c->ninv;
    if (entry >= c->nitems) return 0;
    const cn_item *t = &c->items[entry];
    int k = item_kind_parse(t->kind);
    if (k < 0 || item_equip_slot((item_kind)k) == EQ_NONE) return 0;
    snprintf(out, n, "%s %d", t->equipped ? "UNEQUIP" : "EQUIP", t->id);
    return 1;
}

int cn_work_list(char (*out)[40], int max)
{
    /* Prima gli oggetti, a set per materiale (dal cuoio, il piu' accessibile, ai metalli pregiati) e in ogni set
     * dalla testa ai piedi, poi armi e borsa; quindi le raffinazioni e le merci del mercante. */
    static const material MO[MAT_COUNT] = { MAT_LEATHER, MAT_COPPER, MAT_ZINC, MAT_LEAD, MAT_BRASS, MAT_STEEL,
                                            MAT_SILVER, MAT_GOLD, MAT_WHITE_STEEL, MAT_PRECIOUS_STEEL };
    static const item_kind KO[IT_COUNT] = { IT_HELM, IT_PAULDRONS, IT_CHEST, IT_GLOVES, IT_PANTS, IT_BOOTS,
                                            IT_SHIELD, IT_SWORD, IT_AXE, IT_MACE, IT_DAGGER, IT_SPEAR, IT_BAG };
    int n = 0, cnt;
    for (int mi = 0; mi < MAT_COUNT; mi++)
        for (int ki = 0; ki < IT_COUNT && n < max; ki++) {
            recipe_cost rc;
            if (recipe_cost_for(KO[ki], MO[mi], &rc) == 0)
                snprintf(out[n++], 40, "CRAFT %s %s", item_kind_name(KO[ki]), material_name(MO[mi]));
        }
    const refine_recipe *r = refine_list(&cnt);
    for (int i = 0; i < cnt && n < max; i++) snprintf(out[n++], 40, "REFINE %s", r[i].product);
    for (int i = 0; shop_item(i) && n < max; i++) snprintf(out[n++], 40, "BUY %s", shop_item(i));   /* dal mercante */
    return n;
}

int cn_npc_actions(const cn_npc *n, char (*cmd)[40], char (*label)[32], int max)
{
    static const char *CARE[5] = { "pane e acqua", "paglia e zuppa", "letto normale", "letto di lusso", "carne e arrosto" };
    int k = 0;
#define ADD(l, ...) do { if (k < max) { snprintf(cmd[k], 40, __VA_ARGS__); snprintf(label[k], 32, "%s", l); k++; } } while (0)
    if (n->follow) ADD("resta qui", "FOLLOW %d 0", n->id);
    else ADD("seguimi", "FOLLOW %d 1", n->id);
    ADD("in miniera", "TASK %d mine", n->id);
    ADD("a caccia", "TASK %d hunt", n->id);
    if (n->task[0] && strcmp(n->task, "none")) ADD("richiama", "TASK %d none", n->id);
    for (int i = 0; i < 5; i++) ADD(CARE[i], "CARE %d %d", n->id, i);
    ADD("congeda", "DISMISS %d", n->id);
#undef ADD
    return k;
}

#define ACT(lbl, txt, pr, ...) do { if (k < max) { cn_menu_act *a_ = &out[k++]; memset(a_, 0, sizeof *a_); \
    snprintf(a_->cmd, sizeof a_->cmd, __VA_ARGS__); snprintf(a_->label, sizeof a_->label, "%s", lbl); \
    a_->needs_text = txt; snprintf(a_->prompt, sizeof a_->prompt, "%s", pr); } } while (0)

int cn_item_actions(const cnet *c, int entry, int facing, cn_menu_act *out, int max)
{
    int k = 0;
    char cmd[64], lbl[32];
    if (entry < 0) return 0;
    if (entry < c->ninv) {
        const char *it = c->inv[entry].name;
        if (cn_entry_command(c, entry, facing, cmd, sizeof cmd)) {
            snprintf(lbl, sizeof lbl, "%.31s", cmd);
            ACT(lbl, 0, "", "%s", cmd);
        }
        const gem_info *g = !strncmp(it, "gem_", 4) ? gem_find(it + 4) : NULL;
        if (g && g->rarity == GEM_RARE) {
            /* composte con le rare possedute, prese in ordine di nome fino al numero richiesto */
            int cnt, nc;
            const gem_info *all = gem_list(&cnt);
            const composite_gem *cg = composite_gems(&nc);
            for (int j = 0; j < nc; j++) {
                char list[200] = "";
                int need = cg[j].rare_gems, len = 0;
                for (int i = 0; i < cnt && need > 0; i++) {
                    if (all[i].rarity != GEM_RARE) continue;
                    char key[40];
                    snprintf(key, sizeof key, "gem_%s", all[i].name);
                    long have = cn_inv_qty(c, key);
                    for (; have > 0 && need > 0; have--, need--)
                        len += snprintf(list + len, sizeof list - (size_t)len, "%s%s", len ? "," : "", all[i].name);
                }
                if (need > 0) continue;
                snprintf(lbl, sizeof lbl, "componi %s", cg[j].name);
                if (cg[j].stat_bonus > 1) ACT(lbl, 1, "nome della rosa (se nuova)", "COMPOSE %s", list);
                else ACT(lbl, 0, "", "COMPOSE %s", list);
            }
        }
        return k;
    }
    int e = entry - c->ninv;
    if (e >= c->nitems) return 0;
    const cn_item *t = &c->items[e];
    int kind = item_kind_parse(t->kind), mat = material_parse(t->material);
    if (kind >= 0 && (item_equip_slot((item_kind)kind) != EQ_NONE || kind == IT_BAG))
        ACT(t->equipped ? "togli" : "indossa", 0, "", "%s %d", t->equipped ? "UNEQUIP" : "EQUIP", t->id);
    for (int i = 0; i < c->nitems; i++) {
        const cn_item *o = &c->items[i];
        if (kind >= 0 && t->level < item_max_level((item_kind)kind) && o->id != t->id && !strcmp(o->kind, t->kind) &&
            !strcmp(o->material, t->material) && o->level == t->level) {
            snprintf(lbl, sizeof lbl, "sali al livello %d (gemello)", (t->level + 1) % 100);
            ACT(lbl, 0, "", "FUSE %d %d", t->id, o->id);
            break;
        }
    }
    int slots = kind >= 0 && mat >= 0 ? item_stone_slots((item_kind)kind, (material)mat, t->level) : 0;
    for (int i = 0; i < c->ninv && t->ngems < slots; i++) {
        const char *it = c->inv[i].name;
        if (strncmp(it, "gem_", 4) != 0) continue;
        snprintf(lbl, sizeof lbl, "incastona %.20s", it + 4);
        ACT(lbl, 0, "", "SOCKET %d %s", t->id, it + 4);
    }
    return k;
}

int cn_prop_actions(const cnet *c, const cn_prop *p, cn_menu_act *out, int max)
{
    int k = 0;
    char lbl[32];
    if (p->mine) {
        ACT("dai una chiave", 1, "a chi?", "GIVEKEY %d", p->id);
        ACT("togli una chiave", 1, "a chi?", "REVOKEKEY %d", p->id);
        for (int i = 0; i < c->nnpcs; i++) {
            snprintf(lbl, sizeof lbl, "guardiano: %.18s", c->npcs[i].name);
            ACT(lbl, 1, "parola d'ordine", "GUARD %d %d", p->id, c->npcs[i].id);
        }
        if (p->guardian_npc) ACT("togli il guardiano", 0, "", "UNGUARD %d", p->id);
    } else if (p->has_key) {
        ACT("di' la parola d'ordine", 1, "parola d'ordine", "PASSWORD %d", p->id);
    }
    return k;
}
#undef ACT

int cn_arms(const cnet *c, double *attack, double *defense)
{
    if (!c->have_arms) return -1;
    if (attack) *attack = c->arms[0];
    if (defense) *defense = c->arms[1];
    return 0;
}

int cn_in_safe_zone(const cnet *c, int gx, int gy)
{
    for (int i = 0; i < c->nsafe; i++)
        if (gx >= c->safe[i].x1 && gx <= c->safe[i].x2 && gy >= c->safe[i].y1 && gy <= c->safe[i].y2) return 1;
    return 0;
}

long cn_mark_seconds(const cnet *c)
{
    if (c->mark_s <= 0) return 0;
    long left = c->mark_s - (long)((plat_time_ms() - c->mark_at) / 1000u);
    return left > 0 ? left : 0;
}

int cn_notice_pop(cnet *c, char *out, size_t n)
{
    if (c->notice_r == c->notice_w) return 0;
    snprintf(out, n, "%s", c->notice[c->notice_r++ & 7]);
    return 1;
}

int cn_work_pop(cnet *c, int *id, int *kind, int *dir)
{
    if (c->work_r == c->work_w) return 0;
    const int *w = c->work[c->work_r & 15];
    *id = w[0]; *kind = w[1]; *dir = w[2];
    c->work_r++;
    return 1;
}

int cn_swing_pop(cnet *c, int *id, int *dir)
{
    if (c->swing_r == c->swing_w) return 0;
    *id = c->swing[c->swing_r & 15][0];
    *dir = c->swing[c->swing_r & 15][1];
    c->swing_r++;
    return 1;
}
