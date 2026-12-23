#define _POSIX_C_SOURCE 200809L
#include "script.h"
#include "../gfbasic/gf_basic.h"
#include "../platform/platform.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_SUBS      512
#define MAX_INCLUDE   8
#define SUBNAME_MAX   96
#define LOG_MAX       4096
#define QUEUE_MAX     32

struct script {
    lworld   *lw;
    GF_BASIC *bas;
    char    (*subs)[SUBNAME_MAX];
    int       nsubs;
    int       actor;
    char      err[256];
    char      log[LOG_MAX];
    size_t    loglen;
    script_give_fn give;
    void     *give_ctx;
    int       running;                       /* gf_basic_run non e' rientrante: gli eventi annidati si accodano */
    struct { char sub[SUBNAME_MAX]; int actor; } q[QUEUE_MAX];
    int       qhead, qcount;
};

/* ---- buffer testuale dinamico ---- */
typedef struct { char *p; size_t len, cap; } sbuf;

static int sb_add(sbuf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 1024;
        while (nc < b->len + n + 1) nc *= 2;
        char *np = realloc(b->p, nc);
        if (!np) return -1;
        b->p = np; b->cap = nc;
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = 0;
    return 0;
}

static void lower(char *s) { for (; *s; s++) *s = (char)tolower((unsigned char)*s); }

static int ieq_prefix(const char *s, const char *kw)
{
    size_t n = strlen(kw);
    if (strncasecmp(s, kw, n) != 0) return 0;
    return s[n] == 0 || isspace((unsigned char)s[n]) || s[n] == '(' || s[n] == '"';
}

/* ---- funzioni esposte al BASIC ---- */
static script *ctx(void *u) { return u; }

static GfbValue f_actor(int argc, GfbValue *argv, void *u)
{ (void)argc; (void)argv; return gfb_val_int(ctx(u)->actor); }

static GfbValue f_findobj(int argc, GfbValue *argv, void *u)
{
    if (argc < 1 || argv[0].type != GFB_STR) return gfb_val_int(0);
    return gfb_val_int(lg_find_obj(ctx(u)->lw, argv[0].s));
}

static GfbValue f_teleport(int argc, GfbValue *argv, void *u)
{
    if (argc < 3) return gfb_val_int(-1);
    return gfb_val_int(lg_teleport(ctx(u)->lw, (int)gfb_to_int_pub(&argv[0]),
                                   (int)gfb_to_int_pub(&argv[1]), (int)gfb_to_int_pub(&argv[2])));
}

static GfbValue f_move(int argc, GfbValue *argv, void *u)
{
    if (argc < 2) return gfb_val_int(0);
    return gfb_val_int(lg_step(ctx(u)->lw, (int)gfb_to_int_pub(&argv[0]), (lg_dir)gfb_to_int_pub(&argv[1])));
}

static GfbValue f_setblock(int argc, GfbValue *argv, void *u)
{
    if (argc < 2) return gfb_val_int(0);
    lg_obj_set_blocking(ctx(u)->lw, (int)gfb_to_int_pub(&argv[0]), gfb_to_int_pub(&argv[1]) != 0);
    return gfb_val_int(1);
}

static GfbValue f_objx(int argc, GfbValue *argv, void *u)
{
    int x = -1;
    if (argc >= 1) lg_obj_pos(ctx(u)->lw, (int)gfb_to_int_pub(&argv[0]), &x, NULL);
    return gfb_val_int(x);
}

static GfbValue f_objy(int argc, GfbValue *argv, void *u)
{
    int y = -1;
    if (argc >= 1) lg_obj_pos(ctx(u)->lw, (int)gfb_to_int_pub(&argv[0]), NULL, &y);
    return gfb_val_int(y);
}

static GfbValue f_give(int argc, GfbValue *argv, void *u)
{
    script *s = ctx(u);
    if (argc < 2 || argv[0].type != GFB_STR || !s->give) return gfb_val_int(0);
    s->give(s->give_ctx, s->actor, argv[0].s, gfb_to_int_pub(&argv[1]));
    return gfb_val_int(1);
}

static void log_add(script *s, const char *tag, const char *msg)
{
    int n = snprintf(s->log + s->loglen, LOG_MAX - s->loglen, "%s%s\n", tag, msg);
    if (n > 0 && s->loglen + (size_t)n < LOG_MAX) s->loglen += (size_t)n;
}

static GfbValue f_log(int argc, GfbValue *argv, void *u)
{
    if (argc >= 1 && argv[0].type == GFB_STR) log_add(ctx(u), "LOG:", argv[0].s);
    return gfb_val_int(1);
}

static GfbValue f_animation(int argc, GfbValue *argv, void *u)
{
    if (argc >= 1 && argv[0].type == GFB_STR) log_add(ctx(u), "ANIM:", argv[0].s);
    return gfb_val_int(1);
}

/* ---- API ---- */
static const struct { const char *name; GfExternFn fn; } FUNCS[] = {
    { "ACTOR", f_actor }, { "FINDOBJ", f_findobj }, { "TELEPORT", f_teleport },
    { "MOVE", f_move }, { "SETBLOCK", f_setblock }, { "OBJX", f_objx }, { "OBJY", f_objy },
    { "GAMELOG", f_log }, { "ANIMATION", f_animation }, { "GIVE", f_give },
};
#define NFUNCS ((int)(sizeof FUNCS / sizeof FUNCS[0]))

/* In BASIC una funzione si chiama in un'espressione: la chiamata usata come istruzione
 * (ANIMATION("x")) viene riscritta in "_R% = ANIMATION("x")", anche dopo THEN/ELSE. */
static int is_engine_call(const char *p)
{
    size_t n = 0;
    while (isalnum((unsigned char)p[n]) || p[n] == '_') n++;
    if (!n || p[n] != '(') return 0;
    for (int i = 0; i < NFUNCS; i++)
        if (strlen(FUNCS[i].name) == n && strncasecmp(FUNCS[i].name, p, n) == 0) return 1;
    return 0;
}

static void emit_line(sbuf *dst, const char *line)
{
    const char *t = line;
    while (isspace((unsigned char)*t)) t++;
    /* ricerca dell'ultimo THEN/ELSE: istruzione singola dopo di essi */
    const char *tail = t;
    for (const char *q = t; *q; q++) {
        int th = strncasecmp(q, "THEN", 4) == 0 && (q == t || isspace((unsigned char)q[-1]));
        int el = strncasecmp(q, "ELSE", 4) == 0 && (q == t || isspace((unsigned char)q[-1]));
        if ((th || el) && isspace((unsigned char)q[4])) {
            tail = q + 4;
            while (isspace((unsigned char)*tail)) tail++;
        }
    }
    if (is_engine_call(tail)) {
        sb_add(dst, line, (size_t)(tail - line));
        sb_add(dst, "_R% = ", 6);
        sb_add(dst, tail, strlen(tail));
    } else {
        sb_add(dst, line, strlen(line));
    }
    sb_add(dst, "\n", 1);
}

/* ---- preprocessore ---- */
typedef struct {
    sbuf top;        /* istruzioni fuori da SUB                */
    sbuf subs;       /* corpi delle subroutine (come etichette) */
    script *s;
    int in_sub;
} prep;

static void dirname_of(const char *path, char *out, size_t n)
{
    const char *sl = strrchr(path, '/');
    if (!sl) { snprintf(out, n, "."); return; }
    snprintf(out, n, "%.*s", (int)(sl - path), path);
}

static int expand(prep *pp, const char *path, int depth)
{
    script *s = pp->s;
    if (depth > MAX_INCLUDE) { snprintf(s->err, sizeof s->err, "INCLUDE troppo annidati: %s", path); return -1; }
    size_t sz;
    uint8_t *txt = plat_file_read(path, &sz);
    if (!txt) { snprintf(s->err, sizeof s->err, "file non leggibile: %s", path); return -1; }
    char dir[256];
    dirname_of(path, dir, sizeof dir);

    int rc = 0;
    char *save, *line = strtok_r((char *)txt, "\n", &save);
    for (; line && rc == 0; line = strtok_r(NULL, "\n", &save)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\r' || isspace((unsigned char)line[l - 1]))) line[--l] = 0;
        const char *t = line;
        while (isspace((unsigned char)*t)) t++;

        if (ieq_prefix(t, "INCLUDE")) {
            const char *q = strchr(t, '"'), *e = q ? strchr(q + 1, '"') : NULL;
            if (!e) { snprintf(s->err, sizeof s->err, "INCLUDE malformato in %s", path); rc = -1; break; }
            char name[200], full[512];
            snprintf(name, sizeof name, "%.*s", (int)(e - q - 1), q + 1);
            snprintf(full, sizeof full, "%s/%s", dir, name);
            rc = expand(pp, full, depth + 1);
        } else if (ieq_prefix(t, "SUB")) {
            const char *n = t + 3;
            while (isspace((unsigned char)*n)) n++;
            char name[SUBNAME_MAX];
            size_t i = 0;
            while ((isalnum((unsigned char)n[i]) || n[i] == '_') && i < sizeof name - 1) { name[i] = n[i]; i++; }
            name[i] = 0;
            if (!i || pp->in_sub || s->nsubs >= MAX_SUBS) {
                snprintf(s->err, sizeof s->err, "SUB non valida in %s: %s", path, t); rc = -1; break;
            }
            lower(name);
            strcpy(s->subs[s->nsubs++], name);
            pp->in_sub = 1;
            sb_add(&pp->subs, name, strlen(name));
            sb_add(&pp->subs, ":\n", 2);
        } else if (ieq_prefix(t, "END") && ieq_prefix(t + 3 + strspn(t + 3, " \t"), "SUB")) {
            if (!pp->in_sub) { snprintf(s->err, sizeof s->err, "END SUB senza SUB in %s", path); rc = -1; break; }
            pp->in_sub = 0;
            sb_add(&pp->subs, "RETURN\n", 7);
        } else {
            emit_line(pp->in_sub ? &pp->subs : &pp->top, line);
        }
    }
    plat_free(txt);
    return rc;
}

static const char *KIND[LG_EV_COUNT] = { "step", "touch", "action" };

static void on_event(void *c, const lg_event *ev)
{
    script *s = c;
    char sub[SUBNAME_MAX + 16];
    snprintf(sub, sizeof sub, "on_%s_%s", KIND[ev->kind], ev->name);
    lower(sub);
    script_call(s, sub, ev->actor);   /* subroutine assente = nessun effetto */
}

script *script_create(lworld *lw)
{
    script *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->lw = lw;
    s->subs = calloc(MAX_SUBS, SUBNAME_MAX);
    s->bas = gf_basic_create();
    if (!s->subs || !s->bas) { script_destroy(s); return NULL; }
    for (int i = 0; i < NFUNCS; i++) gf_basic_add_function(s->bas, FUNCS[i].name, FUNCS[i].fn, s);
    lg_set_event_handler(lw, on_event, s);
    return s;
}

void script_destroy(script *s)
{
    if (!s) return;
    if (s->bas) gf_basic_destroy(s->bas);
    free(s->subs);
    free(s);
}

int script_load(script *s, const char *path)
{
    prep pp = { .s = s };
    s->nsubs = 0;
    s->err[0] = 0;
    int rc = expand(&pp, path, 0);
    if (rc == 0 && pp.in_sub) { snprintf(s->err, sizeof s->err, "SUB senza END SUB"); rc = -1; }
    if (rc == 0) {
        sbuf prog = { 0 };
        sb_add(&prog, pp.top.p ? pp.top.p : "", pp.top.len);
        for (int i = 0; i < s->nsubs; i++) {
            char l[SUBNAME_MAX * 2 + 48];
            int n = snprintf(l, sizeof l, "IF EVT$ = \"%s\" THEN GOSUB %s\n", s->subs[i], s->subs[i]);
            sb_add(&prog, l, (size_t)n);
        }
        sb_add(&prog, "END\n", 4);
        if (pp.subs.p) sb_add(&prog, pp.subs.p, pp.subs.len);
        if (gf_basic_set_program(s->bas, prog.p) != 0) {
            snprintf(s->err, sizeof s->err, "%s", gf_basic_get_error(s->bas));
            rc = -1;
        }
        free(prog.p);
    }
    free(pp.top.p);
    free(pp.subs.p);
    return rc;
}

int script_has_sub(const script *s, const char *sub)
{
    for (int i = 0; i < s->nsubs; i++)
        if (strcasecmp(s->subs[i], sub) == 0) return 1;
    return 0;
}

static int run_one(script *s, const char *sub, int actor)
{
    char name[SUBNAME_MAX];
    snprintf(name, sizeof name, "%s", sub);
    lower(name);
    s->actor = actor;
    gf_basic_set_var_str(s->bas, "EVT$", name);
    int rc = gf_basic_run(s->bas);
    if (rc != 0) snprintf(s->err, sizeof s->err, "%s", gf_basic_get_error(s->bas));
    return rc;
}

int script_call(script *s, const char *sub, int actor)
{
    if (!script_has_sub(s, sub)) return 1;
    if (s->running) {                         /* chiamata da dentro uno script: differisci */
        if (s->qcount >= QUEUE_MAX) return -1;
        int i = (s->qhead + s->qcount++) % QUEUE_MAX;
        snprintf(s->q[i].sub, SUBNAME_MAX, "%s", sub);
        s->q[i].actor = actor;
        return 0;
    }
    s->running = 1;
    int rc = run_one(s, sub, actor);
    int budget = 64;                          /* catene di eventi senza fine vengono troncate */
    while (s->qcount > 0) {
        if (budget-- <= 0) { s->qcount = 0; snprintf(s->err, sizeof s->err, "catena di eventi troncata"); rc = -1; break; }
        char next[SUBNAME_MAX];
        int a = s->q[s->qhead].actor;
        snprintf(next, sizeof next, "%s", s->q[s->qhead].sub);
        s->qhead = (s->qhead + 1) % QUEUE_MAX;
        s->qcount--;
        if (run_one(s, next, a) != 0) rc = -1;
    }
    s->running = 0;
    return rc == 0 ? 0 : -1;
}

void script_set_give_handler(script *s, script_give_fn fn, void *c) { s->give = fn; s->give_ctx = c; }

const char *script_error(const script *s) { return s->err; }
const char *script_log(const script *s)   { return s->log; }
void script_log_clear(script *s)          { s->log[0] = 0; s->loglen = 0; }
