#define _GNU_SOURCE                 /* strncasecmp da strings.h */
#include "web.h"
#include "../common/auth.h"
#include "../rules/life.h"
#include "../rules/rules.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* strcasestr non c'e' su Windows: ricerca senza distinguere le maiuscole */
static const char *find_nocase(const char *s, const char *what)
{
    size_t n = strlen(what);
    for (; *s; s++) if (strncasecmp(s, what, n) == 0) return s;
    return NULL;
}

#define MAX_CONN     8
#define MAX_SESS     16
#define REQ_MAX      8192
#define SESS_IDLE_S  900
#define MAP_RX       9       /* riquadri visibili a destra/sinistra */
#define MAP_RY       5

typedef struct { plat_sock *sock; char buf[REQ_MAX]; int len; uint64_t born; } conn_t;
typedef struct { char token[AUTH_KEY_HEX]; int used; client_t *cl; int64_t last; } sess_t;

struct web {
    server    *s;
    plat_sock *listener;
    conn_t     conn[MAX_CONN];
    sess_t     sess[MAX_SESS];
};

/* ---- buffer di risposta ---- */
typedef struct { char *p; size_t len, cap; } sb;

static void sb_cat(sb *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 4096;
        while (nc < b->len + n + 1) nc *= 2;
        char *np = realloc(b->p, nc);
        if (!np) return;
        b->p = np; b->cap = nc;
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = 0;
}

static void sb_str(sb *b, const char *s) { sb_cat(b, s, strlen(s)); }

static void sb_printf(sb *b, const char *fmt, ...) PLAT_PRINTF(2, 3);
static void sb_printf(sb *b, const char *fmt, ...)
{
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0) sb_cat(b, tmp, (size_t)(n < (int)sizeof tmp ? n : (int)sizeof tmp - 1));
}

static void sb_esc(sb *b, const char *s)
{
    for (; *s; s++) {
        switch (*s) {
        case '<': sb_str(b, "&lt;"); break;
        case '>': sb_str(b, "&gt;"); break;
        case '&': sb_str(b, "&amp;"); break;
        case '"': sb_str(b, "&quot;"); break;
        case '\'': sb_str(b, "&#39;"); break;
        default: sb_cat(b, s, 1);
        }
    }
}

/* ---- richiesta ---- */
typedef struct {
    char method[8], path[96];
    char cookie_sid[AUTH_KEY_HEX], cookie_mk[AUTH_KEY_HEX];
    char body[1024];
} req_t;

static int hexval(int c) { return isdigit(c) ? c - '0' : (tolower(c) - 'a' + 10); }

/* Valore di `key` in un form urlencoded; copia decodificata in out. Ritorna 1 se presente. */
static int form_get(const char *body, const char *key, char *out, size_t n)
{
    size_t kl = strlen(key);
    const char *p = body;
    while (*p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            p += kl + 1;
            size_t o = 0;
            while (*p && *p != '&' && o + 1 < n) {
                if (*p == '+') out[o++] = ' ', p++;
                else if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
                    out[o++] = (char)(hexval(p[1]) * 16 + hexval(p[2]));
                    p += 3;
                } else out[o++] = *p++;
            }
            out[o] = 0;
            return 1;
        }
        const char *amp = strchr(p, '&');
        if (!amp) break;
        p = amp + 1;
    }
    if (n) out[0] = 0;
    return 0;
}

static int parse_request(char *raw, req_t *r)
{
    memset(r, 0, sizeof *r);
    char *eol = strstr(raw, "\r\n");
    if (!eol) return -1;
    *eol = 0;
    char path[200];
    if (sscanf(raw, "%7s %199s", r->method, path) != 2) return -1;
    char *q = strchr(path, '?');
    if (q) *q = 0;
    snprintf(r->path, sizeof r->path, "%.95s", path);           /* percorsi piu' lunghi: troncati */
    *eol = '\r';
    char *hdr_end = strstr(raw, "\r\n\r\n");
    if (!hdr_end) return -1;
    *hdr_end = 0;
    for (char *l = eol + 2; l && *l; ) {
        char *nx = strstr(l, "\r\n");
        if (nx) *nx = 0;
        if (strncasecmp(l, "Cookie:", 7) == 0) {
            const char *c = l + 7;
            for (const char *p = c; *p; ) {
                while (*p == ' ' || *p == ';') p++;
                if (strncmp(p, "sid=", 4) == 0) { sscanf(p + 4, "%64[0-9a-f]", r->cookie_sid); }
                else if (strncmp(p, "mk=", 3) == 0) { sscanf(p + 3, "%64[0-9a-f]", r->cookie_mk); }
                const char *sc = strchr(p, ';');
                if (!sc) break;
                p = sc + 1;
            }
        }
        l = nx ? nx + 2 : NULL;
    }
    snprintf(r->body, sizeof r->body, "%s", hdr_end + 4);
    return 0;
}

/* ---- sessioni ---- */
static sess_t *sess_find(web *w, const char *token)
{
    if (strlen(token) != 64) return NULL;
    for (int i = 0; i < MAX_SESS; i++)
        if (w->sess[i].used && strcmp(w->sess[i].token, token) == 0) return &w->sess[i];
    return NULL;
}

static void sess_end(web *w, sess_t *se)
{
    if (se->cl) srv_drop_client(w->s, se->cl);
    memset(se, 0, sizeof *se);
}

static sess_t *sess_new(web *w, client_t *cl)
{
    for (int i = 0; i < MAX_SESS; i++) {
        if (w->sess[i].used) continue;
        unsigned char raw[32];
        if (plat_random(raw, sizeof raw) != 0) return NULL;
        sess_t *se = &w->sess[i];
        memset(se, 0, sizeof *se);
        for (int k = 0; k < 32; k++) sprintf(se->token + k * 2, "%02x", raw[k]);
        se->used = 1; se->cl = cl; se->last = plat_time_unix();
        return se;
    }
    return NULL;
}

/* ---- pagine ---- */
static const char *WX[] = { "sereno", "nuvoloso", "nebbia", "pioggia", "neve", "temporale" };
static const char *SEASONS[] = { "primavera", "estate", "autunno", "inverno" };

static void page_begin(sb *b, const char *title)
{
    sb_str(b, "<!doctype html><html lang=\"it\"><head><meta charset=\"utf-8\">"
              "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
    sb_esc(b, title);
    sb_str(b, "</title><style>"
              "body{font-family:sans-serif;max-width:46rem;margin:1rem auto;padding:0 1rem;background:#1b1f24;color:#e6e6e6}"
              "a{color:#8ab4f8}input,select,button{font-size:1rem;padding:.35rem;margin:.15rem}"
              "pre{background:#0d1014;padding:.5rem;line-height:1.15;overflow:auto}"
              ".err{color:#ff8a80}.ok{color:#9be29b}.bar{background:#400;width:12rem;height:.8rem;display:inline-block}"
              ".bar i{display:block;height:100%;background:#2e9e3a}"
              "table td{padding:.1rem .6rem}</style></head><body>");
}

static void page_end(sb *b) { sb_str(b, "</body></html>"); }

static void form_open(sb *b, const char *action) { sb_printf(b, "<form method=\"post\" action=\"%s\">", action); }

static void status_line(sb *b, server *s)
{
    int online = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) if (s->cl[i].obj && s->cl[i].authed) online++;
    int64_t now = plat_time_unix();
    int w = s->cfg.weather_random ? s->wx_cur
            : (int)weather_for_zone(weather_from_wmo(s->cfg.weather_code), (climate_zone)s->cfg.climate_zone, life_agri_season(now));
    sb_printf(b, "<p>Giocatori online: %d &middot; ore %02d &middot; %s &middot; %s</p>", online, life_hour(now),
              SEASONS[life_agri_season(now)], WX[w >= 0 && w < 6 ? w : 0]);
}

static void page_home(sb *b, server *s, const char *msg, int is_err)
{
    page_begin(b, "altworld");
    sb_str(b, "<h1>altworld</h1>");
    status_line(b, s);
    if (msg && *msg) { sb_printf(b, "<p class=\"%s\">", is_err ? "err" : "ok"); sb_esc(b, msg); sb_str(b, "</p>"); }
    sb_str(b, "<h2>Accedi</h2>");
    form_open(b, "/login");
    sb_str(b, "<input name=\"u\" placeholder=\"utente\" required maxlength=\"24\" autocomplete=\"username\"> "
              "<input name=\"p\" type=\"password\" placeholder=\"password\" required maxlength=\"64\" autocomplete=\"current-password\"> "
              "<button>Entra</button></form>"
              "<p><a href=\"/register\">Registrati</a> &middot; <a href=\"/reset\">Password dimenticata</a></p>");
    page_end(b);
}

static void page_register(sb *b, const char *msg)
{
    page_begin(b, "Registrazione");
    sb_str(b, "<h1>Registrazione</h1>");
    if (msg && *msg) { sb_str(b, "<p class=\"err\">"); sb_esc(b, msg); sb_str(b, "</p>"); }
    form_open(b, "/register");
    sb_str(b, "<p><input name=\"u\" placeholder=\"utente (3-24)\" required maxlength=\"24\"></p>"
              "<p><input name=\"p\" type=\"password\" placeholder=\"password (8-64, senza spazi)\" required maxlength=\"64\"></p>"
              "<p><input name=\"e\" type=\"email\" placeholder=\"e-mail (per il reset)\" required maxlength=\"80\"></p>"
              "<p><button>Crea l'account</button></p></form>"
              "<p>Il browser riceve una chiave locale che certifica questa macchina: servira' per reimpostare la password.</p>"
              "<p><a href=\"/\">Indietro</a></p>");
    page_end(b);
}

static void page_reset(sb *b, const char *msg, int is_err, int step2)
{
    page_begin(b, "Reimposta la password");
    sb_str(b, "<h1>Reimposta la password</h1>");
    if (msg && *msg) { sb_printf(b, "<p class=\"%s\">", is_err ? "err" : "ok"); sb_esc(b, msg); sb_str(b, "</p>"); }
    sb_str(b, "<p>Funziona solo dalla macchina (browser) con cui hai creato l'account.</p>");
    form_open(b, "/reset");
    sb_str(b, "<h2>1. Chiedi il codice</h2><input name=\"u\" placeholder=\"utente\" required maxlength=\"24\"> "
              "<button>Invia il codice all'e-mail</button></form>");
    form_open(b, "/reset2");
    sb_str(b, "<h2>2. Imposta la nuova password</h2><p><input name=\"u\" placeholder=\"utente\" required maxlength=\"24\"></p>"
              "<p><input name=\"c\" placeholder=\"codice a 6 cifre\" required maxlength=\"6\" pattern=\"[0-9]{6}\"></p>"
              "<p><input name=\"p\" type=\"password\" placeholder=\"nuova password\" required maxlength=\"64\"></p>"
              "<p><button>Cambia la password</button></p></form><p><a href=\"/\">Indietro</a></p>");
    (void)step2;
    page_end(b);
}

typedef struct { sb *b; int items; } listctx;

static void row_inv(void *x, const char *a, const char *q, const char *c, const char *d)
{
    (void)c; (void)d;
    listctx *l = x;
    sb_str(l->b, "<tr><td>"); sb_esc(l->b, a); sb_str(l->b, "</td><td>"); sb_esc(l->b, q); sb_str(l->b, "</td></tr>");
}

static void row_item(void *x, const char *id, const char *kind, const char *mat, const char *lvl)
{
    listctx *l = x;
    sb_printf(l->b, "<tr><td>#%s</td><td>", id);
    sb_esc(l->b, kind); sb_str(l->b, " "); sb_esc(l->b, mat);
    sb_printf(l->b, "</td><td>livello %s</td></tr>", lvl);
    l->items++;
}

static void dir_form(sb *b, const char *act, int d, const char *label)
{
    form_open(b, "/act");
    sb_printf(b, "<input type=\"hidden\" name=\"a\" value=\"%s\"><input type=\"hidden\" name=\"d\" value=\"%d\">"
                 "<button>%s</button></form>", act, d, label);
}

static void page_game(sb *b, web *w, sess_t *se)
{
    server *s = w->s;
    client_t *c = se->cl;
    int px = 0, py = 0;
    lg_obj_pos(s->lw, c->obj, &px, &py);
    page_begin(b, "altworld");
    sb_str(b, "<meta http-equiv=\"refresh\" content=\"3\" id=\"r\">");   /* aggiornamento semplice, senza script */
    sb_str(b, "<h1>"); sb_esc(b, c->user); sb_str(b, "</h1>");
    status_line(b, s);
    int pct = c->maxhp > 0 ? (int)(100.0 * (c->hp < 0 ? 0 : c->hp) / c->maxhp) : 0;
    sb_printf(b, "<p>Salute %.0f / %.0f <span class=\"bar\"><i style=\"width:%d%%\"></i></span>%s</p>",
              c->hp < 0 ? 0 : c->hp, c->maxhp, pct, c->incap ? " <b class=\"err\">INABILE</b>" : "");
    sb_printf(b, "<p>Posizione (%d, %d) &middot; passi %ld &middot; agilita' %d</p>", px, py, c->st.steps, c->st.agility);

    /* mappa testuale attorno al giocatore */
    sb_str(b, "<pre>");
    for (int y = py - MAP_RY; y <= py + MAP_RY; y++) {
        for (int x = px - MAP_RX; x <= px + MAP_RX; x++) {
            char ch = '.';
            if (!lg_in_world(s->lw, x, y)) ch = ' ';
            else if (x == px && y == py) ch = '@';
            else {
                char kind[16]; double hp;
                int other = 0;
                for (int i = 0; i < MAX_CLIENTS; i++) {
                    int ox, oy;
                    if (s->cl[i].obj && lg_obj_pos(s->lw, s->cl[i].obj, &ox, &oy) == 0 && ox == x && oy == y) other = 1;
                }
                if (srv_mob_at(s, x, y, kind, sizeof kind, &hp)) ch = 'M';
                else if (other) ch = 'P';
                else {
                    int o = lg_first_obj_at(s->lw, x, y);
                    if (o) {
                        const char *n = lg_obj_name(s->lw, o);
                        ch = !strncmp(n, "porta", 5) ? 'D' : !strcmp(n, "banco") ? 'B' : !strcmp(n, "cassa") ? 'C' : 'o';
                    } else if (lg_blocked(s->lw, x, y, 1)) ch = '#';
                }
            }
            sb_cat(b, &ch, 1);
        }
        sb_str(b, "\n");
    }
    sb_str(b, "</pre><p>@ tu &middot; P giocatori &middot; M mostri &middot; D porta &middot; B banco &middot; C cassa &middot; # ostacolo</p>");

    /* comandi */
    sb_str(b, "<table><tr><td></td><td>");
    dir_form(b, "move", LG_DIR_UP, "&uarr;");
    sb_str(b, "</td><td></td></tr><tr><td>");
    dir_form(b, "move", LG_DIR_LEFT, "&larr;");
    sb_str(b, "</td><td>");
    dir_form(b, "move", LG_DIR_DOWN, "&darr;");
    sb_str(b, "</td><td>");
    dir_form(b, "move", LG_DIR_RIGHT, "&rarr;");
    sb_str(b, "</td></tr></table><p>Azione verso: ");
    dir_form(b, "action", LG_DIR_UP, "su");
    dir_form(b, "action", LG_DIR_DOWN, "giu'");
    dir_form(b, "action", LG_DIR_LEFT, "sinistra");
    dir_form(b, "action", LG_DIR_RIGHT, "destra");
    sb_str(b, "</p>");

    /* messaggi */
    if (c->weblog_n) {
        sb_str(b, "<h2>Messaggi</h2><ul>");
        for (int i = c->weblog_n - 1; i >= 0; i--) { sb_str(b, "<li>"); sb_esc(b, c->weblog[i]); sb_str(b, "</li>"); }
        sb_str(b, "</ul>");
    }

    /* inventario */
    sb_str(b, "<h2>Inventario</h2><table>");
    listctx lc = { b, 0 };
    db_inv_list(s->db, c->ch.id, row_inv, &lc);
    db_items_list(s->db, c->ch.id, row_item, &lc);
    sb_str(b, "</table>");
    form_open(b, "/act");
    sb_str(b, "<input type=\"hidden\" name=\"a\" value=\"craft\"><select name=\"k\">");
    for (int i = 0; i < IT_COUNT; i++) sb_printf(b, "<option>%s</option>", item_kind_name((item_kind)i));
    sb_str(b, "</select><select name=\"m\">");
    for (int i = 0; i < MAT_COUNT; i++) sb_printf(b, "<option>%s</option>", material_name((material)i));
    sb_str(b, "</select><button>Costruisci (vicino al banco)</button></form>");
    form_open(b, "/act");
    sb_str(b, "<input type=\"hidden\" name=\"a\" value=\"fuse\"><input name=\"x\" size=\"4\" placeholder=\"id\"> "
              "<input name=\"y\" size=\"4\" placeholder=\"id\"> <button>Fondi</button></form>");
    form_open(b, "/logout");
    sb_str(b, "<p><button>Esci</button></p></form>");
    page_end(b);
}

/* ---- gestione ---- */
static void respond(plat_sock *sock, int code, const char *status, const char *extra_headers, const sb *body)
{
    char head[768];
    int n = snprintf(head, sizeof head,
                     "HTTP/1.1 %d %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\n"
                     "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
                     "X-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
                     "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; form-action 'self'\r\n%s\r\n",
                     code, status, body ? body->len : 0, extra_headers ? extra_headers : "");
    plat_tcp_send(sock, head, (size_t)n);
    if (body && body->len) plat_tcp_send(sock, body->p, body->len);
}

static void redirect(plat_sock *sock, const char *to, const char *cookies)
{
    char h[512];
    snprintf(h, sizeof h, "Location: %s\r\n%s", to, cookies ? cookies : "");
    respond(sock, 303, "See Other", h, NULL);
}

static void set_cookie(char *out, size_t n, const char *name, const char *val, int max_age)
{
    snprintf(out + strlen(out), n - strlen(out), "Set-Cookie: %s=%s; Path=/; HttpOnly; SameSite=Strict; Max-Age=%d\r\n",
             name, val, max_age);
}

static void handle_request(web *w, conn_t *cn, req_t *r)
{
    server *s = w->s;
    sb b = { 0 };
    char tmp[128], tmp2[128], tmp3[128], tmp4[128], err[128];
    sess_t *se = r->cookie_sid[0] ? sess_find(w, r->cookie_sid) : NULL;
    if (se) se->last = plat_time_unix();
    int post = strcmp(r->method, "POST") == 0;

    if (!strcmp(r->path, "/") && !post) {
        if (se) { redirect(cn->sock, "/game", NULL); return; }
        page_home(&b, s, "", 0);
    } else if (!strcmp(r->path, "/register")) {
        if (!post) page_register(&b, "");
        else {
            form_get(r->body, "u", tmp, sizeof tmp);
            form_get(r->body, "p", tmp2, sizeof tmp2);
            form_get(r->body, "e", tmp3, sizeof tmp3);
            /* la chiave della macchina per il browser la crea il server e resta nel cookie */
            unsigned char raw[32];
            char key[AUTH_KEY_HEX];
            if (plat_random(raw, sizeof raw) != 0) { page_register(&b, "errore interno"); goto send; }
            for (int i = 0; i < 32; i++) sprintf(key + i * 2, "%02x", raw[i]);
            if (srv_account_register(s, tmp, tmp2, tmp3, key, err, sizeof err) != 0) page_register(&b, err);
            else {
                char ck[256] = "";
                set_cookie(ck, sizeof ck, "mk", key, 31536000);
                redirect(cn->sock, "/?m=registrato", ck);
                free(b.p);
                return;
            }
        }
    } else if (!strcmp(r->path, "/login") && post) {
        form_get(r->body, "u", tmp, sizeof tmp);
        form_get(r->body, "p", tmp2, sizeof tmp2);
        if (srv_account_check_login(s, tmp, tmp2, err, sizeof err) != 0) { page_home(&b, s, err, 1); goto send; }
        for (int i = 0; i < MAX_SESS; i++)                 /* un solo accesso per utente */
            if (w->sess[i].used && w->sess[i].cl && !strcmp(w->sess[i].cl->user, tmp)) sess_end(w, &w->sess[i]);
        for (int i = 0; i < MAX_CLIENTS; i++)
            if (s->cl[i].obj && !strcmp(s->cl[i].user, tmp)) { page_home(&b, s, "utente gia' collegato", 1); goto send; }
        client_t *c = srv_alloc_web_client(s);
        if (!c) { page_home(&b, s, "server pieno", 1); goto send; }
        srv_login_client(s, c, tmp);
        if (!c->obj) { memset(c, 0, sizeof *c); page_home(&b, s, "accesso non riuscito", 1); goto send; }
        sess_t *ns = sess_new(w, c);
        if (!ns) { srv_drop_client(s, c); page_home(&b, s, "server pieno", 1); goto send; }
        char ck[256] = "";
        set_cookie(ck, sizeof ck, "sid", ns->token, 900);
        redirect(cn->sock, "/game", ck);
        free(b.p);
        return;
    } else if (!strcmp(r->path, "/logout") && post) {
        if (se) sess_end(w, se);
        char ck[256] = "";
        set_cookie(ck, sizeof ck, "sid", "0", 0);
        redirect(cn->sock, "/", ck);
        free(b.p);
        return;
    } else if (!strcmp(r->path, "/game") && !post) {
        if (!se || !se->cl || !se->cl->obj) { redirect(cn->sock, "/", NULL); free(b.p); return; }
        page_game(&b, w, se);
    } else if (!strcmp(r->path, "/act") && post) {
        if (!se || !se->cl || !se->cl->obj) { redirect(cn->sock, "/", NULL); free(b.p); return; }
        char line[96] = "", a[16] = "", d[8] = "", k[32] = "", m[32] = "";
        form_get(r->body, "a", a, sizeof a);
        int ok = 0;
        if (!strcmp(a, "move") || !strcmp(a, "action")) {
            form_get(r->body, "d", d, sizeof d);
            if (d[0] >= '0' && d[0] <= '3' && !d[1]) { snprintf(line, sizeof line, "%s %s", !strcmp(a, "move") ? "MOVE" : "ACTION", d); ok = 1; }
        } else if (!strcmp(a, "craft")) {
            form_get(r->body, "k", k, sizeof k);
            form_get(r->body, "m", m, sizeof m);
            if (item_kind_parse(k) >= 0 && material_parse(m) >= 0) { snprintf(line, sizeof line, "CRAFT %s %s", k, m); ok = 1; }
        } else if (!strcmp(a, "fuse")) {
            form_get(r->body, "x", tmp, sizeof tmp);
            form_get(r->body, "y", tmp2, sizeof tmp2);
            char *e1, *e2;
            long x = strtol(tmp, &e1, 10), y = strtol(tmp2, &e2, 10);
            if (*tmp && *tmp2 && !*e1 && !*e2 && x > 0 && y > 0) { snprintf(line, sizeof line, "FUSE %ld %ld", x, y); ok = 1; }
        }
        if (ok) srv_handle_line(s, se->cl, line);
        redirect(cn->sock, "/game", NULL);
        free(b.p);
        return;
    } else if (!strcmp(r->path, "/reset")) {
        if (!post) page_reset(&b, "", 0, 0);
        else {
            form_get(r->body, "u", tmp, sizeof tmp);
            if (r->cookie_mk[0]) srv_account_reset_request(s, tmp, r->cookie_mk);
            page_reset(&b, "Se i dati sono corretti riceverai a breve un'e-mail con il codice.", 0, 1);
        }
    } else if (!strcmp(r->path, "/reset2") && post) {
        form_get(r->body, "u", tmp, sizeof tmp);
        form_get(r->body, "c", tmp2, sizeof tmp2);
        form_get(r->body, "p", tmp3, sizeof tmp3);
        (void)tmp4;
        if (!r->cookie_mk[0] || srv_account_reset_do(s, tmp, tmp2, tmp3, r->cookie_mk, err, sizeof err) != 0)
            page_reset(&b, r->cookie_mk[0] ? err : "questa macchina non e' quella dell'account", 1, 1);
        else page_home(&b, s, "Password cambiata: ora puoi accedere.", 0);
    } else {
        page_begin(&b, "Non trovato");
        sb_str(&b, "<h1>404</h1><p><a href=\"/\">Home</a></p>");
        page_end(&b);
        respond(cn->sock, 404, "Not Found", NULL, &b);
        free(b.p);
        return;
    }
send:
    respond(cn->sock, 200, "OK", NULL, &b);
    free(b.p);
}

/* ---- API ---- */
web *web_create(server *s, const char *bind, int port, int *bound, char *err, size_t errn)
{
    if (port == 80 || port == 8080) { snprintf(err, errn, "porta web %d riservata ad altri server: scegline un'altra", port); return NULL; }
    web *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->s = s;
    w->listener = plat_tcp_listen_on(bind, port, bound);
    if (!w->listener) { snprintf(err, errn, "porta web %d non disponibile", port); free(w); return NULL; }
    return w;
}

void web_destroy(web *w)
{
    if (!w) return;
    for (int i = 0; i < MAX_SESS; i++) if (w->sess[i].used) sess_end(w, &w->sess[i]);
    for (int i = 0; i < MAX_CONN; i++) if (w->conn[i].sock) plat_tcp_close(w->conn[i].sock);
    plat_tcp_close(w->listener);
    free(w);
}

void web_poll(web *w)
{
    uint64_t now = plat_time_ms();
    plat_sock *ns;
    while ((ns = plat_tcp_accept(w->listener)) != NULL) {
        int slot = -1;
        for (int i = 0; i < MAX_CONN; i++) if (!w->conn[i].sock) { slot = i; break; }
        if (slot < 0) { plat_tcp_close(ns); continue; }
        memset(&w->conn[slot], 0, sizeof w->conn[slot]);
        w->conn[slot].sock = ns;
        w->conn[slot].born = now;
    }
    for (int i = 0; i < MAX_CONN; i++) {
        conn_t *cn = &w->conn[i];
        if (!cn->sock) continue;
        int n = plat_tcp_recv(cn->sock, cn->buf + cn->len, REQ_MAX - 1 - (size_t)cn->len);
        int drop = 0;
        if (n < 0) drop = 1;
        else if (n > 0) cn->len += n;
        if (!drop && cn->len > 0) {
            cn->buf[cn->len] = 0;
            char *he = strstr(cn->buf, "\r\n\r\n");
            if (he) {
                /* corpo: attende Content-Length byte */
                long clen = 0;
                const char *cl = find_nocase(cn->buf, "Content-Length:");
                if (cl && cl < he) clen = atol(cl + 15);
                size_t have = (size_t)(cn->len - (he + 4 - cn->buf));
                if (clen > 1000) { drop = 1; }
                else if (have >= (size_t)clen) {
                    req_t r;
                    if (parse_request(cn->buf, &r) == 0) {
                        r.body[clen < (long)sizeof r.body ? clen : (long)sizeof r.body - 1] = 0;
                        handle_request(w, cn, &r);
                    }
                    drop = 1;                              /* HTTP/1.0 semplice: una richiesta per connessione */
                }
            } else if (cn->len >= REQ_MAX - 1) drop = 1;
        }
        if (now - cn->born > 5000) drop = 1;              /* richieste lente (slowloris) chiuse */
        if (drop) { plat_tcp_close(cn->sock); cn->sock = NULL; }
    }
    /* sessioni inattive */
    int64_t t = plat_time_unix();
    for (int i = 0; i < MAX_SESS; i++) {
        sess_t *se = &w->sess[i];
        if (se->used && (t - se->last > SESS_IDLE_S || !se->cl || se->cl->dead)) sess_end(w, se);
    }
}
