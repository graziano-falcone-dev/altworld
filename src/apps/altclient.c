/* altclient.c - client grafico.
 *   altclient [--connect host:porta] --name Nome [--frames N] [--shot file.bmp] [--ui main|inventory|keys]
 *   altclient --host [config/server.cfg] --name Nome       (client + server integrato)
 * Il client mostra l'ambiente e invia input; ogni regola e' decisa dal server.
 * HUD: salute, orologio e meteo in alto, messaggi in basso, nomi sopra gli attori (mob in rosso, NPG in verde),
 * piante sui riquadri. Il tasto menu (X / click destro) apre: inventario, lavora, opzioni dei tasti, chiudi.
 * Nell'inventario e in "lavora" su/giu' scelgono la voce e l'azione (Z / Invio) invia il comando al server:
 * usare cibo e pozioni, seminare davanti, tagliare gemme, indossare o togliere; raffinare e costruire.
 * "compagni" elenca gli NPG (azioni: seguire, compiti, cura, congedo) e permette di assoldarne di nuovi;
 * "proprieta'" gestisce chiavi, guardiano e parola d'ordine. Sugli oggetti l'azione apre gli ordini possibili
 * (indossare, fondere con il gemello, incastonare, comporre gemme). Nomi e parole d'ordine si scrivono in un
 * campo di testo (Invio conferma, Esc annulla, Backspace cancella).
 * Il puntatore del mouse orienta il personaggio; il click agisce sul riquadro di fronte, come Z.
 * Il lato del riquadro viene dalle mappe ("tile N") e le dimensioni degli sprite dai file .meta: l'area visibile
 * e' 10 x 7,5 riquadri. HUD e menu si disegnano su uno strato a 320x240 circa, ingrandito di tile/32. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/render.h"
#include "../engine/input.h"
#include "../engine/keymenu.h"
#include "../engine/light.h"
#include "../engine/font.h"
#include <math.h>
#include "../server/server.h"
#include "../server/client_net.h"
#include "../rules/rules.h"
#include "../rules/life.h"
#include "../common/auth.h"

#define LOG_LINES 4

static int g_tile = 32;                 /* lato del riquadro in pixel (dalle mappe) */
static int g_scr_w = 320, g_scr_h = 240; /* area del mondo disegnata */
static int g_ui = 1;                    /* ingrandimento dello strato HUD */
static int g_hud_w = 320, g_hud_h = 240;
static int g_spawn_x = 10, g_spawn_y = 12;
static int g_indoor_my = -1;            /* prima riga di mappe con gli interni (world.cfg), -1 nessuna */
static lightmap g_light;
static int g_force_hour = -1, g_force_wx = -1;

/* ------------------------------------------------------------------ testo dell'interfaccia
 * L'HUD si disegna a bassa risoluzione e poi si ingrandisce di g_ui: il testo invece si mette in coda e si scrive
 * dopo l'ingrandimento con il carattere vero (antialiasing), a piena risoluzione. Un riempimento disegnato dopo
 * un testo e sopra di esso lo copre (pannelli sopra il registro), come accadeva disegnando subito. */
static gfx_font *g_font, *g_font_title, *g_font_head;   /* testo, titolo gotico, intestazioni gotiche */
static gfx_image *g_hud_img;
#define UIQ_TEXT 512
#define UIQ_FILL 1024
static struct { int x, y, seq, big; uint32_t col; char s[100]; } g_uiq[UIQ_TEXT];
static struct { int x, y, w, h, seq; } g_uif[UIQ_FILL];
static int g_nuiq, g_nuif, g_uiseq;

static int ui_text_hook(void *ctx, gfx_image *dst, int x, int y, const char *s, uint32_t rgb, int scale)
{
    (void)ctx;
    if (dst != g_hud_img || !g_font || g_nuiq >= UIQ_TEXT) return -1;
    int big = scale >= 3 && g_font_head ? 2 : scale >= 2 && g_font_title ? 1 : 0;
    g_uiq[g_nuiq].x = x; g_uiq[g_nuiq].y = y; g_uiq[g_nuiq].col = rgb; g_uiq[g_nuiq].big = big;
    g_uiq[g_nuiq].seq = g_uiseq++;
    snprintf(g_uiq[g_nuiq].s, sizeof g_uiq[g_nuiq].s, "%s", s);
    g_nuiq++;
    return (font_width(big == 2 ? g_font_head : big ? g_font_title : g_font, s) + g_ui - 1) / g_ui;
}

static int ui_width_hook(void *ctx, const char *s, int scale)
{
    (void)ctx;
    if (!g_font) return -1;
    const gfx_font *f = scale >= 3 && g_font_head ? g_font_head : scale >= 2 && g_font_title ? g_font_title : g_font;
    return (font_width(f, s) + g_ui - 1) / g_ui;
}

/* Intestazione di un pannello: gotica a piena risoluzione se c'e' il carattere, altrimenti maiuscolo semplice. */
static void ui_head(gfx_image *dst, int x, int y, const char *s)
{
    if (g_font_head && dst == g_hud_img) { gfx_text(dst, x, y - 3, s, 0xE8C878, 3); return; }
    char up[64];
    size_t i = 0;
    for (; s[i] && i + 1 < sizeof up; i++) up[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    up[i] = 0;
    gfx_text(dst, x, y, up, 0xE8C878, 1);
}

static void ui_fill_hook(void *ctx, gfx_image *dst, int x, int y, int w, int h, uint32_t rgb)
{
    (void)ctx; (void)rgb;
    if (dst != g_hud_img || g_nuif >= UIQ_FILL || w * h < 30) return;
    g_uif[g_nuif].x = x; g_uif[g_nuif].y = y; g_uif[g_nuif].w = w; g_uif[g_nuif].h = h; g_uif[g_nuif].seq = g_uiseq++;
    g_nuif++;
}

/* Carattere della misura giusta per l'ingrandimento dell'HUD: font.bmp per 2, font_x3.bmp ... per 3-6
 * (scripts/art_font.py); se manca, quello per 2. */
static gfx_font *font_for_scale(const char *assets, const char *name)
{
    char b[320], m[320];
    if (g_ui != 2) {
        snprintf(b, sizeof b, "%s/%s_x%d.bmp", assets, name, g_ui); snprintf(m, sizeof m, "%s/%s_x%d.txt", assets, name, g_ui);
        gfx_font *f = font_load(b, m);
        if (f) return f;
    }
    snprintf(b, sizeof b, "%s/%s.bmp", assets, name); snprintf(m, sizeof m, "%s/%s.txt", assets, name);
    return font_load(b, m);
}

static void ui_fonts_load(const char *assets, gfx_image *hud)
{
    if (g_font) { font_free(g_font); g_font = NULL; }
    if (g_font_title) { font_free(g_font_title); g_font_title = NULL; }
    if (g_font_head) { font_free(g_font_head); g_font_head = NULL; }
    if (g_ui < 2) return;                                   /* a scala 1 il carattere del motore va gia' bene */
    g_font = font_for_scale(assets, "font");
    g_font_title = font_for_scale(assets, "font_title");
    g_font_head = font_for_scale(assets, "font_head");
    if (!g_font) return;
    g_hud_img = hud;
    gfx_hooks h = { ui_text_hook, ui_width_hook, ui_fill_hook, NULL };
    gfx_set_hooks(&h);
}

/* Aspetto dei pezzi per materiale: il metallo degli strati del paperdoll e' disegnato in grigio puro (r = g = b,
 * scripts/art_chars.py) e qui viene tinto con la rampa del materiale; il cuoio ha fogli propri. */
static const uint32_t MAT_RAMP[MAT_COUNT][5] = {
    [MAT_COPPER]         = { 0x281008, 0x602C16, 0x964E28, 0xC47642, 0xECAA6E },
    [MAT_ZINC]           = { 0x1E2226, 0x464E54, 0x70787C, 0x9CA4A6, 0xCED4D2 },
    [MAT_LEAD]           = { 0x121218, 0x282A34, 0x40424E, 0x5C5E6A, 0x80828C },
    [MAT_BRASS]          = { 0x2C1E08, 0x624816, 0x9C7A2C, 0xCCAA4A, 0xF0D882 },
    [MAT_STEEL]          = { 0x16171A, 0x323438, 0x54565A, 0x7E8080, 0xB4B2A8 },
    [MAT_SILVER]         = { 0x282A30, 0x5C6068, 0x9498A0, 0xC6CAD0, 0xF0F2F6 },
    [MAT_GOLD]           = { 0x342006, 0x745010, 0xB0841E, 0xE2B83E, 0xFCE88C },
    [MAT_WHITE_STEEL]    = { 0x383A40, 0x70747C, 0xAAAEB4, 0xD6DADE, 0xFAFAFA },
    [MAT_PRECIOUS_STEEL] = { 0x1A1628, 0x3A3254, 0x605682, 0x9288B0, 0xCEC4E2 },
    [MAT_LEATHER]        = { 0x160F0B, 0x2C1E14, 0x442F1E, 0x5E422A, 0x78583A },
};

static sprite_sheet *metal_tinted(const sprite_sheet *s, const uint32_t ramp[5])
{
    static const int STOP[5] = { 20, 50, 85, 125, 178 };      /* grigi della rampa "msteel" */
    if (!s) return NULL;
    sprite_sheet *t = plat_alloc(sizeof *t);
    if (!t) return NULL;
    *t = *s;
    t->img = gfx_create(s->img->w, s->img->h);
    if (!t->img) { plat_free(t); return NULL; }
    for (size_t i = 0; i < (size_t)s->img->w * s->img->h; i++) {
        uint32_t p = s->img->px[i];
        int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
        if (!(p >> 24) || r != g || g != b || r < 14) { t->img->px[i] = p; continue; }
        int k = 0;
        while (k < 3 && r > STOP[k + 1]) k++;
        float f = (float)(r - STOP[k]) / (float)(STOP[k + 1] - STOP[k]);
        if (f < 0) f = 0;
        if (f > 1.3f) f = 1.3f;
        uint32_t c0 = ramp[k], c1 = ramp[k + 1], o = 0xFF000000u;
        for (int sh = 0; sh <= 16; sh += 8) {
            float v = (float)((c0 >> sh) & 255) + f * ((float)((c1 >> sh) & 255) - (float)((c0 >> sh) & 255));
            o |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : (int)v) << sh;
        }
        t->img->px[i] = o;
    }
    return t;
}

/* Icone degli oggetti (icons.bmp/icons.txt da scripts/art_icons.py), disegnate a piena risoluzione. */
#define ICON_MAX 256
static gfx_image *g_icons, *g_icons_small;           /* piccole: righe degli elenchi (icons_small.bmp) */
static gfx_image *g_icons_base, *g_icons_small_base;  /* come da file, per l'HUD ingrandito 2 */
static int g_icon_sz = 64, g_icon_cols = 16, g_nicons, g_small_sz, g_icon_sz0 = 64, g_small_sz0;
static char g_icon_name[ICON_MAX][32];
#define ICONQ_MAX 96
static struct { int x, y, idx, seq, small; } g_iconq[ICONQ_MAX];
static int g_niconq;

static void icons_load(const char *assets)
{
    char b[320];
    snprintf(b, sizeof b, "%s/icons.txt", assets);
    FILE *fp = fopen(b, "r");
    if (!fp) return;
    if (fscanf(fp, "%d %d", &g_icon_sz, &g_icon_cols) != 2 || g_icon_sz <= 0 || g_icon_cols <= 0) { fclose(fp); return; }
    char nm[32];
    int idx;
    while (g_nicons < ICON_MAX && fscanf(fp, "%31s %d", nm, &idx) == 2)
        if (idx == g_nicons) snprintf(g_icon_name[g_nicons++], 32, "%s", nm);
    fclose(fp);
    snprintf(b, sizeof b, "%s/icons.bmp", assets);
    g_icons = g_icons_base = gfx_load_bmp(b);
    snprintf(b, sizeof b, "%s/icons_small.bmp", assets);
    g_icons_small = g_icons_small_base = gfx_load_bmp(b);
    if (g_icons_small) g_small_sz = g_icons_small->w / g_icon_cols;
    g_icon_sz0 = g_icon_sz; g_small_sz0 = g_small_sz;
}

/* Copia ingrandita di num/den al pixel piu' vicino (il colore chiave resta netto). */
static gfx_image *image_scaled(const gfx_image *src, int num, int den)
{
    gfx_image *d = src ? gfx_create(src->w * num / den, src->h * num / den) : NULL;
    if (!d) return NULL;
    for (int y = 0; y < d->h; y++)
        for (int x = 0; x < d->w; x++) d->px[y * d->w + x] = src->px[(y * den / num) * src->w + x * den / num];
    return d;
}

/* Icone della misura dell'HUD: i file sono fatti per l'ingrandimento 2. */
static void icons_rescale(void)
{
    if (g_icons && g_icons != g_icons_base) gfx_destroy(g_icons);
    if (g_icons_small && g_icons_small != g_icons_small_base) gfx_destroy(g_icons_small);
    g_icons = g_icons_base; g_icons_small = g_icons_small_base;
    g_icon_sz = g_icon_sz0; g_small_sz = g_small_sz0;
    if (g_ui == 2 || g_ui < 1) return;
    gfx_image *a = image_scaled(g_icons_base, g_ui, 2), *b = image_scaled(g_icons_small_base, g_ui, 2);
    if (a) { g_icons = a; g_icon_sz = g_icon_sz0 * g_ui / 2; }
    if (b) { g_icons_small = b; g_small_sz = g_small_sz0 * g_ui / 2; }
}

static int icon_index(const char *name)
{
    for (int i = 0; i < g_nicons; i++) if (!strcmp(g_icon_name[i], name)) return i;
    return -1;
}

/* Icona nell'HUD alla posizione (hx, hy) in unita' HUD: si disegna con il testo, dopo l'ingrandimento. */
static void ui_icon_q(int hx, int hy, const char *name, int small)
{
    int i = icon_index(name);
    if (i < 0 || !(small ? g_icons_small : g_icons) || g_niconq >= ICONQ_MAX) return;
    g_iconq[g_niconq].x = hx; g_iconq[g_niconq].y = hy; g_iconq[g_niconq].idx = i; g_iconq[g_niconq].seq = g_uiseq++;
    g_iconq[g_niconq].small = small;
    g_niconq++;
}
static void ui_icon(int hx, int hy, const char *name) { ui_icon_q(hx, hy, name, 0); }
/* Icona piccola (g_small_sz pixel veri) per una riga di elenco. */
static void ui_icon_small(int hx, int hy, const char *name) { ui_icon_q(hx, hy, name, 1); }

/* Scrive il testo in coda sullo schermo ingrandito e svuota le code. */
static void ui_flush(gfx_image *scr)
{
    for (int i = 0; i < g_niconq; i++) {
        int k = g_iconq[i].idx, sm = g_iconq[i].small, sz = sm ? g_small_sz : g_icon_sz;
        int hidden = 0, px = g_iconq[i].x + 1, py = g_iconq[i].y + 1;      /* coperta da un riquadro successivo */
        for (int f = 0; f < g_nuif && !hidden; f++)
            hidden = g_uif[f].seq > g_iconq[i].seq && px >= g_uif[f].x && px < g_uif[f].x + g_uif[f].w &&
                     py >= g_uif[f].y && py < g_uif[f].y + g_uif[f].h;
        if (hidden) continue;
        gfx_blit(scr, g_iconq[i].x * g_ui, g_iconq[i].y * g_ui, sm ? g_icons_small : g_icons, (k % g_icon_cols) * sz,
                 (k / g_icon_cols) * sz, sz, sz);
    }
    g_niconq = 0;
    for (int i = 0; i < g_nuiq; i++) {
        int hidden = 0, px = g_uiq[i].x + 1, py = g_uiq[i].y + 2;
        for (int k = 0; k < g_nuif && !hidden; k++)
            hidden = g_uif[k].seq > g_uiq[i].seq && px >= g_uif[k].x && px < g_uif[k].x + g_uif[k].w &&
                     py >= g_uif[k].y && py < g_uif[k].y + g_uif[k].h;
        if (hidden) continue;
        font_draw(scr, g_uiq[i].big == 2 ? g_font_head : g_uiq[i].big ? g_font_title : g_font, g_uiq[i].x * g_ui, g_uiq[i].y * g_ui, g_uiq[i].s,
                  g_uiq[i].col, 1);
    }
    g_nuiq = g_nuif = 0;
}   /* prove: --hour e --weather impongono ora e tempo */
static int g_light_ok;

/* Luce della scena: ambiente per ora e tempo, torcia del personaggio (px,py; <0 nessuna), fuochi, camini, candele
 * e finestre accese dalle mappe; meteo solo all'aperto. */
static void apply_lighting(gfx_image *scr, altworld *w, int cam_x, int cam_y, int hour, int wx, int indoor,
                           int px, int py, uint64_t now)
{
    if (!g_light_ok) {
        if (light_init(&g_light, scr->w, scr->h, 4, 0.55f) != 0) return;
        g_light_ok = 1;
    }
    uint32_t tint;
    float lv;
    light_ambient(hour, wx, indoor, &tint, &lv);
    float flash = indoor ? 0 : weather_draw(scr, wx, now, cam_x, cam_y);
    light_begin(&g_light, tint, lv);
    float dark = 1.0f - lv, T = g_tile, ft = (float)(now % 100000) / 1000.0f;
    if (px >= 0) light_add(&g_light, px - cam_x + g_tile / 2, py - cam_y + g_tile / 4, (int)(T * (2.6f + dark * 1.4f)),
                           0xFFD0A0, 0.15f + dark * 0.95f);
    int gx0 = cam_x / g_tile - 6, gx1 = (cam_x + scr->w) / g_tile + 6, gy0 = cam_y / g_tile - 6, gy1 = (cam_y + scr->h) / g_tile + 6;
    for (int gy = gy0; gy <= gy1; gy++)
        for (int gx = gx0; gx <= gx1; gx++) {
            if (gx < 0 || gy < 0 || !world_has_tile(w, gx, gy)) continue;
            for (int layer = 0; layer < 6; layer++) {
                int id = world_tile(w, layer, gx, gy);
                if (id != 36 && id != 52 && id != 53 && id != 62 && id != 70 && id != 74 && id != 81) continue;
                int sx = gx * g_tile - cam_x + g_tile / 2, sy = gy * g_tile - cam_y + g_tile / 2;
                float fl = 0.88f + 0.08f * sinf(ft * 9.1f + gx * 1.7f) + 0.05f * sinf(ft * 23.0f + gy * 3.1f);   /* tremolio */
                switch (id) {
                case 52: light_add(&g_light, sx, sy, (int)(T * 4.2f * fl), 0xFF9040, (0.55f + dark * 1.1f) * fl); break;
                case 62: light_add(&g_light, sx, sy + g_tile / 3, (int)(T * 3.6f * fl), 0xFF8A3C, (0.5f + dark) * fl); break;
                case 70: light_add(&g_light, sx, sy - g_tile / 4, (int)(T * 2.4f * fl), 0xFFC070, (0.45f + dark * 0.7f) * fl); break;
                case 36: light_add(&g_light, sx, sy + g_tile / 3, (int)(T * 1.7f), 0xFFB860, 0.10f + dark * 0.8f); break;
                case 81: light_add(&g_light, sx, sy + g_tile / 4, (int)(T * 3.4f * fl), 0xFF7A28, (0.5f + dark * 0.95f) * fl); break;
                case 53: light_add(&g_light, sx, sy, (int)(T * 1.4f), 0xB070FF, 0.15f + dark * 0.5f); break;
                case 74: if (indoor) light_add(&g_light, sx, sy + g_tile, (int)(T * 2.2f), 0xC0B0FF, 0.35f); break;
                }
                break;
            }
        }
    light_grime(&g_light, cam_x, cam_y, indoor ? 0.25f : 0.5f, g_tile * 4);   /* macchie: niente griglia visibile */
    g_light.flash = flash;
    light_apply(&g_light, scr);
}  /* punto di comparsa (world.cfg): sfondo della schermata d'accesso */
#define P(v) ((v) * g_tile / 32)        /* misure dei segnaposto, scritte per riquadri da 32 */

static void *server_thread(void *p) { server_run(p); return NULL; }

static const char *SEASON[4] = { "primavera", "estate", "autunno", "inverno" };
static const char *WEATHER[6] = { "sereno", "nuvole", "nebbia", "pioggia", "neve", "temporale" };

typedef struct { char line[LOG_LINES][80]; int n; } msglog;

/* Eventi del server da raccontare in italiano nel registro (gli altri restano come arrivano). */
static const char *ev_italian(const char *e)
{
    if (!strncmp(e, "INN:room", 8)) return "hai preso una stanza: sali le scale e mettiti a letto";
    if (!strcmp(e, "REST:start")) return "ti metti a letto: forze e ferite si riprendono in fretta";
    if (!strcmp(e, "REST:full")) return "ti svegli riposato";
    if (!strcmp(e, "REST:up")) return "ti alzi dal letto";
    if (!strcmp(e, "REST:hurt")) return "ti svegli di soprassalto!";
    return NULL;
}

static void log_add(msglog *l, const char *s)
{
    if (l->n == LOG_LINES) { memmove(l->line[0], l->line[1], sizeof l->line[0] * (LOG_LINES - 1)); l->n--; }
    snprintf(l->line[l->n++], sizeof l->line[0], "%.79s", s);
}

/* Riquadro scuro sotto il testo, per leggerlo su qualsiasi terreno. */
static void label(gfx_image *scr, int cx, int y, const char *s, uint32_t rgb)
{
    int w = gfx_text_width(s, 1);
    gfx_fill_argb(scr, cx - w / 2 - 2, y - 1, w + 3, 7, 0x90000000);
    gfx_text(scr, cx - w / 2, y, s, rgb, 1);
}

/* ------------------------------------------------------------------ pannello di pietra in basso
 * Ampolla della vita a sinistra, ampolla del carico a destra, cintura (4 posti: cibo e pozioni, tasti 1-4) e
 * registro al centro. Disegno originale in stile gotico: pietra scura scolpita con profili di bronzo. */
#define PANEL_H 40
#define BELT_N 4
static int panel_y(void) { return g_hud_h - PANEL_H; }

static uint32_t phash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Pietra: blocchi sfalsati con giunti scuri, grana e venature. */
static void stone_fill(gfx_image *scr, int x0, int y0, int w, int h, int bh)
{
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= scr->h) continue;
        int row = (y - y0) / bh, off = (row & 1) * 13;
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || x >= scr->w) continue;
            int bx = (x - x0 + off) / 26, jx = (x - x0 + off) % 26, jy = (y - y0) % bh;
            int v = 40 + (int)(phash(bx * 7 + row, row * 13 + bx) % 14) + (int)(phash(x, y) % 9) - 4;
            if (jx == 0 || jy == 0) v = 16;                     /* giunto */
            else if (jx == 1 || jy == 1) v += 10;               /* spigolo illuminato */
            else if (jx == 25 || jy == bh - 1) v -= 9;
            scr->px[y * scr->w + x] = 0xFF000000u | (uint32_t)(v + 4) << 16 | (uint32_t)(v + 1) << 8 | (uint32_t)(v - 3 < 0 ? 0 : v - 3);
        }
    }
}

/* Cintura: i posti scelti dal giocatore (belt.1..4 nella configurazione, "metti nella cintura" in borsa); i posti
 * vuoti o con una cosa finita si riempiono con i primi consumabili della borsa non gia' in cintura.
 * out[i] NULL = posto vuoto. Ritorna BELT_N. */
static char g_belt[BELT_N][40];

static int belt_items(cnet *net, const char **out, long *qty)
{
    for (int i = 0; i < BELT_N; i++) {
        out[i] = NULL; qty[i] = 0;
        long q = g_belt[i][0] ? cn_inv_qty(net, g_belt[i]) : 0;
        if (q > 0) {
            for (int e = 0; e < cn_inv_count(net); e++) {
                long q2;
                const char *k = cn_inv_at(net, e, &q2);
                if (!strcmp(k, g_belt[i])) { out[i] = k; qty[i] = q; break; }
            }
        }
    }
    for (int e = 0, i = 0; e < cn_inv_count(net) && i < BELT_N; e++) {
        long q;
        const char *k = cn_inv_at(net, e, &q);
        if (q <= 0 || !consumable_find(k)) continue;
        int dup = 0;
        for (int j = 0; j < BELT_N; j++) if (out[j] && !strcmp(out[j], k)) dup = 1;
        if (dup) continue;
        while (i < BELT_N && (out[i] || (g_belt[i][0] && cn_inv_qty(net, g_belt[i]) > 0))) i++;
        if (i < BELT_N) { out[i] = k; qty[i] = q; i++; }
    }
    return BELT_N;
}

static void belt_load(const config *c)
{
    char k[16];
    for (int i = 0; i < BELT_N; i++) {
        snprintf(k, sizeof k, "belt.%d", i + 1);
        snprintf(g_belt[i], sizeof g_belt[i], "%s", cfg_get(c, k, ""));
    }
}

static int g_menu_open;                 /* un pannello e' aperto: niente scritte al centro in basso */
static void draw_hud(gfx_image *scr, cnet *net, const msglog *log)
{
    char b[96];
    int hour, season, wx;
    gfx_fill_argb(scr, 0, 0, g_hud_w, 10, 0xA0080604);
    gfx_fill_argb(scr, 0, 10, g_hud_w, 1, 0xFF5A4226);
    if (cn_clock(net, &hour, &season, &wx) == 0 && season >= 0 && season < 4 && wx >= 0 && wx < 6) {
        snprintf(b, sizeof b, "%02d:00 %s %s", hour, SEASON[season], WEATHER[wx]);
        gfx_text(scr, g_hud_w - 2 - gfx_text_width(b, 1), 2, b, 0xE0E0A0, 1);
    }
    {
        static const char *ST[5] = { "strength", "agility", "dexterity", "intellect", "luck" };
        static const char *IT[5] = { "forza", "agilita'", "destrezza", "intelletto", "fortuna" };
        int bx = 2;
        for (int i = 0; i < 5; i++) {
            int v = cn_buff(net, ST[i]);
            if (!v) continue;
            snprintf(b, sizeof b, "+%d %s", v, IT[i]);
            gfx_fill_rect(scr, bx, 1, gfx_text_width(b, 1) + 3, 8, 0x203820);
            bx += gfx_text(scr, bx + 1, 2, b, 0x80FF80, 1) + 5;
        }
        if (cn_dot(net)[0]) {
            snprintf(b, sizeof b, "%s", cn_dot(net));
            gfx_fill_rect(scr, bx, 1, gfx_text_width(b, 1) + 3, 8, 0x402020);
            gfx_text(scr, bx + 1, 2, b, 0xFF8080, 1);
        }
    }
    /* pannello */
    int py = panel_y();
    stone_fill(scr, 0, py, g_hud_w, PANEL_H, 10);
    gfx_fill_argb(scr, 0, py, g_hud_w, 1, 0xFF0A0806);
    gfx_fill_argb(scr, 0, py + 1, g_hud_w, 1, 0xFFA8844A);
    gfx_fill_argb(scr, 0, py + 2, g_hud_w, 1, 0xFF5A4226);
    for (int side = 0; side < 2; side++) {                      /* nicchie delle ampolle */
        int cx = side ? g_hud_w - 24 : 24;
        gfx_fill_argb(scr, cx - 21, py + 3, 42, PANEL_H - 3, 0xFF141110);
        gfx_fill_argb(scr, cx - 22, py + 3, 1, PANEL_H - 3, 0xFF5A4226);
        gfx_fill_argb(scr, cx + 21, py + 3, 1, PANEL_H - 3, 0xFF5A4226);
    }
    /* cintura */
    const char *bk[BELT_N];
    long bq[BELT_N];
    belt_items(net, bk, bq);
    int bx0 = 52;
    for (int i = 0; i < BELT_N; i++) {
        int x = bx0 + i * 17, y = py + 8;
        gfx_fill_argb(scr, x - 1, y - 1, 16, 16, 0xFF5A4226);
        gfx_fill_argb(scr, x, y, 14, 14, 0xFF0C0907);
        gfx_fill_argb(scr, x, y, 14, 1, 0xFF201812);
        if (bk[i]) {
            ui_icon_small(x + 2, y + 2, bk[i]);
            snprintf(b, sizeof b, "%ld", bq[i] > 99 ? 99 : bq[i]);
            gfx_text(scr, x + 14 - gfx_text_width(b, 1), y + 9, b, 0xE8D8A0, 1);
        }
        snprintf(b, sizeof b, "%d", i + 1);
        gfx_text(scr, x + 5, y + 16, b, 0x8A7A5A, 1);
    }
    /* registro */
    int lx = bx0 + BELT_N * 17 + 6, lw = g_hud_w - 48 - lx - 4;
    gfx_fill_argb(scr, lx - 2, py + 5, lw + 4, PANEL_H - 8, 0xC0080604);
    gfx_fill_argb(scr, lx - 2, py + 5, lw + 4, 1, 0xFF3A2C1C);
    int first = log->n > 4 ? log->n - 4 : 0;
    for (int i = first; i < log->n; i++)
        gfx_text(scr, lx + 1, py + 7 + 8 * (i - first), log->line[i], i == log->n - 1 ? 0xE8DCC4 : 0xA89C88, 1);

    if (cn_incapacitated(net)) label(scr, g_hud_w / 2, g_hud_h / 2 - 20, "INABILE - SOCCORSO O PIETRA", 0xFF6060);
    {
        const cn_actor *me = cn_actor_by_id(net, cn_self(net));
        int y = py - 10;
        if (me && !g_menu_open && cn_in_safe_zone(net, me->gx, me->gy)) { label(scr, g_hud_w / 2, y, "zona consacrata", 0xA0C0FF); y -= 8; }
        long mk = cn_mark_seconds(net);
        if (mk > 0) {
            snprintf(b, sizeof b, "MARCHIATO %ldg %ldh", mk / 86400, mk % 86400 / 3600);
            label(scr, g_hud_w / 2, y, b, 0xFF4040);
        }
    }
    if (cn_dead(net)) label(scr, g_hud_w / 2, g_hud_h / 2 - 10, "MORTE DEFINITIVA", 0xFF2020);
    /* numeri sotto le ampolle (scritti con il testo, a piena risoluzione) */
    double hp, maxhp, wt, wcap, bonus;
    if (cn_hp(net, &hp, &maxhp) == 0 && maxhp > 0) {
        snprintf(b, sizeof b, "%.0f/%.0f", hp < 0 ? 0 : hp, maxhp);
        gfx_text(scr, 24 - gfx_text_width(b, 1) / 2, py + PANEL_H - 9, b, 0xF0D0C0, 1);
    }
    if (cn_stamina(net, &wt, &wcap) == 0 && wcap > 0) {
        snprintf(b, sizeof b, "%.0f/%.0f", wt, wcap);
        gfx_text(scr, g_hud_w - 24 - gfx_text_width(b, 1) / 2, py + PANEL_H - 9, b, 0xC8E8C0, 1);
    } else if (cn_load(net, &wt, &wcap, &bonus) == 0 && wcap > 0) {
        snprintf(b, sizeof b, "%.0f/%.0f", wt, wcap);
        gfx_text(scr, g_hud_w - 24 - gfx_text_width(b, 1) / 2, py + PANEL_H - 9, b, 0xE8D8A0, 1);
    }
}

/* Ampolla di vetro a piena risoluzione: bulbo con liquido al livello frac, collo e tappo, riflesso. */
static void draw_flask(gfx_image *scr, int cx, int cy, int r, float frac, uint32_t liq, float t)
{
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    int lr = (liq >> 16) & 255, lg = (liq >> 8) & 255, lb = liq & 255;
    float level = (float)cy + (float)r - frac * 2.0f * (float)r;
    for (int y = cy - r - r / 2; y <= cy + r; y++) {
        if (y < 0 || y >= scr->h) continue;
        for (int x = cx - r - 2; x <= cx + r + 2; x++) {
            if (x < 0 || x >= scr->w) continue;
            float dx = (float)(x - cx), dy = (float)(y - cy), d = sqrtf(dx * dx + dy * dy);
            int neck = y < cy - r + 4 && abs(x - cx) <= r / 3;
            if (d > r + 2 && !neck) continue;
            uint32_t *p = &scr->px[y * scr->w + x], o;
            if (neck) {
                if (y < cy - r - r / 2 + r / 4) o = 0xFF6A4A2A - (uint32_t)((abs(x - cx) * 3) << 16);   /* tappo */
                else o = abs(x - cx) == r / 3 ? 0xFF8A7A5A : 0xFF202428;
            } else if (d > r) o = 0xFF8A6A3A;                      /* orlo di bronzo */
            else {
                float wave = 1.2f * sinf(t * 2.2f + dx * 0.25f);
                float rim = d / (float)r;                           /* 0 centro, 1 bordo */
                if ((float)y >= level + wave) {
                    float k = 1.05f - 0.55f * rim * rim - 0.25f * (dy + r) / (2.0f * r);
                    if ((float)y < level + wave + 2) k += 0.35f;   /* superficie */
                    int rr = (int)(lr * k), gg = (int)(lg * k), bb = (int)(lb * k);
                    o = 0xFF000000u | (uint32_t)(rr > 255 ? 255 : rr) << 16 | (uint32_t)(gg > 255 ? 255 : gg) << 8 |
                        (uint32_t)(bb > 255 ? 255 : bb);
                } else {
                    int v = (int)(14 + 10 * rim);
                    o = 0xFF000000u | (uint32_t)v << 16 | (uint32_t)(v + 2) << 8 | (uint32_t)(v + 5);
                }
                /* riflesso del vetro in alto a sinistra */
                float hx = dx + r * 0.38f, hy = dy + r * 0.42f;
                float hl = 1.0f - (hx * hx + hy * hy * 2.2f) / (r * r * 0.09f);
                if (hl > 0) {
                    int a = (int)(hl * 150);
                    uint32_t c = o;
                    int rr = (int)((c >> 16) & 255) + a, gg = (int)((c >> 8) & 255) + a, bb = (int)(c & 255) + a;
                    o = 0xFF000000u | (uint32_t)(rr > 255 ? 255 : rr) << 16 | (uint32_t)(gg > 255 ? 255 : gg) << 8 |
                        (uint32_t)(bb > 255 ? 255 : bb);
                }
            }
            *p = o;
        }
    }
}

static void draw_flasks(gfx_image *scr, cnet *net, uint64_t now)
{
    double hp, maxhp, wt, wcap, bonus;
    int cy = (panel_y() + 17) * g_ui, r = 15 * g_ui;
    float t = (float)(now % 100000) / 1000.0f;
    if (cn_hp(net, &hp, &maxhp) == 0 && maxhp > 0) draw_flask(scr, 24 * g_ui, cy, r, (float)(hp / maxhp), 0xB01818, t);
    if (cn_stamina(net, &wt, &wcap) == 0 && wcap > 0)          /* vigore (stamina) a destra */
        draw_flask(scr, (g_hud_w - 24) * g_ui, cy, r, (float)(wt / wcap), 0x2E9A48, t + 1.7f);
    else if (cn_load(net, &wt, &wcap, &bonus) == 0 && wcap > 0)
        draw_flask(scr, (g_hud_w - 24) * g_ui, cy, r, (float)(wt / wcap), 0xC08A20, t + 1.7f);
    (void)bonus;
}

enum { UI_GAME = 0, UI_MAIN, UI_INVENTORY, UI_KEYS, UI_WORK, UI_NPC, UI_PROPS, UI_ACT, UI_EQUIP, UI_EQPICK, UI_RES };
/* Voci del menu principale: i primi cinque sono i pannelli con la loro scorciatoia (azione di input). */
#define MAIN_N 10
enum { MM_KEYS = 5, MM_RES, MM_SERVER, MM_BACK, MM_QUIT };
static const int MAIN_ACT[5] = { ACT_BAG, ACT_EQUIP, ACT_WORK, ACT_PARTY, ACT_PROPS };
static const char *MAIN_MENU[MAIN_N] = { "borsa", "equipaggiamento", "lavora", "compagni", "proprieta'",
                                         "opzioni tasti", "risoluzione", "server", "torna al gioco", "esci dal gioco" };
#define DEFAULT_SERVER "localhost:2912"   /* server.address nel file di configurazione */

/* "host:porta" (porta assente: 2912). Ritorna 0 se l'indirizzo e' accettabile. */
static int parse_address(const char *a, char *host, size_t n, int *port)
{
    while (*a == ' ') a++;
    const char *colon = strrchr(a, ':');
    size_t hl = colon ? (size_t)(colon - a) : strlen(a);
    while (hl > 0 && a[hl - 1] == ' ') hl--;
    if (hl == 0 || hl >= n) return -1;
    snprintf(host, n, "%.*s", (int)hl, a);
    *port = colon ? atoi(colon + 1) : 2912;
    return *port > 0 && *port < 65536 ? 0 : -1;
}

/* ------------------------------------------------------------------ risoluzione
 * La risoluzione e' la misura del disegno del gioco: piu' e' grande, piu' celle del mondo si vedono. La misura
 * della finestra invece ingrandisce o riduce tutto il disegno (plat_window). Si salva in video.resolution. */
static const int RES_LIST[][2] = { { 640, 360 }, { 800, 448 }, { 960, 544 }, { 1120, 640 }, { 1280, 720 },
                                   { 1440, 816 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 } };
#define RES_N ((int)(sizeof RES_LIST / sizeof RES_LIST[0]))

/* Ingrandimento dell'HUD per una risoluzione: l'interfaccia resta grande uguale rispetto al disegno
 * (2 a 960x544 con riquadri da 64, 4 a 1920x1080), mai sotto 2 se c'e' il carattere vero. */
static int g_ui_base = 2;
static int ui_scale_for(int h)
{
    int k = (int)((double)h * g_ui_base / (g_tile * 8.5) + 0.5);
    if (k < g_ui_base) k = g_ui_base < 2 ? g_ui_base : 2;
    if (k > 6) k = 6;
    return k;
}

static void res_label(int i, char *b, size_t n)
{
    int w = RES_LIST[i][0], h = RES_LIST[i][1];
    snprintf(b, n, "%d x %d   (%d,%d x %d,%d celle)", w, h, w / g_tile, w % g_tile * 10 / g_tile, h / g_tile,
             h % g_tile * 10 / g_tile);
}

static void draw_res_menu(gfx_image *scr, int sel)
{
    int w = 190, x = g_hud_w / 2 - w / 2, y = g_hud_h / 2 - 70, h = 30 + RES_N * 10;
    char b[64];
    gfx_panel(scr, x, y, w, h);
    ui_head(scr, x + 6, y + 4, "Risoluzione");
    for (int i = 0; i < RES_N; i++) {
        int ly = y + 16 + i * 10, cur = RES_LIST[i][0] == g_scr_w && RES_LIST[i][1] == g_scr_h;
        if (i == sel) gfx_select_bar(scr, x + 2, ly - 1, w - 4, 9);
        res_label(i, b, sizeof b);
        gfx_text(scr, x + 8, ly, b, cur ? 0xE8C878 : 0xD8CCB0, 1);
        if (cur) gfx_text(scr, x + w - 14, ly, "*", 0xE8C878, 1);
    }
    gfx_text(scr, x + 6, y + h - 11, "invio: applica  esc: indietro", 0x9090B0, 1);
}

/* Cambia la misura del disegno: nuovi strati, luce e buffer della finestra. Ritorna 0 se riuscito. */
static char g_assets_dir[320];
static int apply_resolution(int w, int h, gfx_image **scr, gfx_image **hud, plat_window *win)
{
    int old_ui = g_ui;
    g_ui = ui_scale_for(h);
    w -= w % (2 * g_ui); h -= h % (2 * g_ui);
    gfx_image *ns = gfx_create(w, h), *nh = gfx_create(w / g_ui, h / g_ui);
    if (!ns || !nh) { if (ns) gfx_destroy(ns); if (nh) gfx_destroy(nh); return -1; }
    gfx_destroy(*scr); gfx_destroy(*hud);
    *scr = ns; *hud = nh;
    g_scr_w = w; g_scr_h = h; g_hud_w = w / g_ui; g_hud_h = h / g_ui;
    if (g_hud_img) g_hud_img = nh;
    if (g_ui != old_ui) { ui_fonts_load(g_assets_dir, nh); icons_rescale(); }
    g_nuiq = g_nuif = g_niconq = 0;
    if (g_light_ok) { light_free(&g_light); g_light_ok = 0; }
    plat_window_set_buffer(win, w, h);
    return 0;
}

/* Nomi italiani per posti, tipi e materiali degli oggetti. */
static const char *SLOT_IT[EQ_COUNT] = { "elmo", "corazza", "gambali", "stivali", "guanti", "spallacci", "scudo", "arma" };
/* Righe del pannello: gli 8 posti del corpo, poi due borse (EQ_COUNT, EQ_COUNT + 1). */
#define EQ_ROWS (EQ_COUNT + 2)
static const char *row_name(int r) { return r < EQ_COUNT ? SLOT_IT[r] : r == EQ_COUNT ? "borsa 1" : "borsa 2"; }
static int item_slot(const cn_item *it)
{
    int k = item_kind_parse(it->kind);
    return k == IT_BAG ? EQ_COUNT : k < 0 ? EQ_NONE : (int)item_equip_slot((item_kind)k);
}

static const cn_item *slot_worn(cnet *net, int slot);

/* Oggetti indossabili nel posto `slot`: indici in cn_item_at, l'indossato per primo. */
static int slot_items(cnet *net, int slot, int *out, int max)
{
    int n = 0;
    if (slot >= EQ_COUNT) {                         /* borsa: quella di questa riga, poi quelle non indossate */
        const cn_item *w = slot_worn(net, slot);
        for (int i = 0; i < cn_item_count(net) && n < max; i++) if (cn_item_at(net, i) == w) out[n++] = i;
        for (int i = 0; i < cn_item_count(net) && n < max; i++) {
            const cn_item *it = cn_item_at(net, i);
            if (item_slot(it) == EQ_COUNT && !it->equipped) out[n++] = i;
        }
        return n;
    }
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < cn_item_count(net) && n < max; i++) {
            const cn_item *it = cn_item_at(net, i);
            if (item_slot(it) == slot && (it->equipped != 0) == (pass == 0)) out[n++] = i;
        }
    return n;
}

static const cn_item *slot_worn(cnet *net, int slot)
{
    int skip = slot >= EQ_COUNT ? slot - EQ_COUNT : 0;   /* seconda borsa: la seconda indossata */
    if (slot >= EQ_COUNT) slot = EQ_COUNT;
    for (int i = 0; i < cn_item_count(net); i++) {
        const cn_item *it = cn_item_at(net, i);
        if (it->equipped && item_slot(it) == slot && skip-- == 0) return it;
    }
    return NULL;
}

static const char *item_it(const char *key, char *out, size_t n);
static void item_full_name(const cn_item *it, char *out, size_t n);

/* Pannello equipaggiamento: un posto per riga con l'oggetto indossato; Invio apre la scelta. In UI_EQPICK la
 * seconda colonna elenca gli oggetti per il posto scelto (prima riga: "togli"). */
static void draw_equip(gfx_image *scr, cnet *net, int slot_sel, int pick, int pick_sel)
{
    char b[96], ic[40];
    int x = g_hud_w - 232, y = 12, w = 230, h = g_hud_h - 52;
    gfx_panel(scr, x, y, w, h);
    ui_head(scr, x + 4, y + 3, pick ? "Scegli cosa indossare" : "Equipaggiamento");
    int ly = y + 14;
    if (!pick) {
        for (int sl = 0; sl < EQ_ROWS; sl++, ly += 12) {
            const cn_item *it = slot_worn(net, sl);
            int idx[64], have = slot_items(net, sl, idx, 64);
            if (sl == slot_sel) gfx_select_bar(scr, x + 2, ly - 1, w - 4, 12);
            gfx_text(scr, x + 6, ly + 2, row_name(sl), 0xC0C0A0, 1);
            if (it) {
                item_full_name(it, b, sizeof b);
                snprintf(ic, sizeof ic, "%.15s_%.20s", it->kind, it->material);
                ui_icon_small(x + 56, ly, ic);
            } else snprintf(b, sizeof b, have ? "nulla (%d in borsa)" : "nulla", have);
            gfx_text(scr, x + 70, ly + 2, b, it ? 0xD8CCB0 : 0x808090, 1);
        }
    } else {
        int idx[64], n = slot_items(net, slot_sel, idx, 64);
        snprintf(b, sizeof b, "posto: %s", row_name(slot_sel));
        gfx_text(scr, x + 6, ly, b, 0xC0C0A0, 1);
        ly += 10;
        for (int r = 0; r <= n; r++, ly += 12) {
            if (r == pick_sel) gfx_select_bar(scr, x + 2, ly - 1, w - 4, 12);
            if (r == 0) { gfx_text(scr, x + 20, ly + 2, "(niente: togli)", 0xD8CCB0, 1); continue; }
            const cn_item *it = cn_item_at(net, idx[r - 1]);
            char nm[64];
            item_full_name(it, nm, sizeof nm);
            snprintf(ic, sizeof ic, "%.15s_%.20s", it->kind, it->material);
            ui_icon_small(x + 5, ly, ic);
            snprintf(b, sizeof b, "%s%s", nm, it->equipped ? "  (indossato)" : "");
            gfx_text(scr, x + 20, ly + 2, b, it->equipped ? 0xE8C878 : 0xD8CCB0, 1);
        }
        if (n == 0) gfx_text(scr, x + 6, ly + 4, "nessun oggetto per questo posto", 0x808090, 1);
    }
    double att, def;
    if (cn_arms(net, &att, &def) == 0) {
        snprintf(b, sizeof b, "attacco %.1f  difesa %.1f", att, def);
        gfx_text(scr, x + 4, y + h - 20, b, 0xA0E0A0, 1);
    }
    gfx_text(scr, x + 4, y + h - 10, pick ? "invio: indossa  esc: indietro" : "invio: cambia  esc: chiudi", 0x9090B0, 1);
}

/* ------------------------------------------------------------------ pannello "lavora" con anteprima */
static int list_first(int sel, int rows);
static const char *KIND_IT[IT_COUNT] = { "spada", "scudo", "guanti", "stivali", "spallacci", "corazza", "gambali",
                                         "elmo", "borsa", "ascia", "mazza", "pugnale", "lancia" };

static const char *metal_it(const char *m)
{
    static const char *EN[] = { "copper", "zinc", "lead", "brass", "steel", "silver", "gold", "white_steel",
                                "precious_steel", "leather", "iron" };
    static const char *IT[] = { "rame", "zinco", "piombo", "ottone", "acciaio", "argento", "oro", "acciaio bianco",
                                "acciaio prezioso", "cuoio", "ferro" };
    for (size_t i = 0; i < sizeof EN / sizeof EN[0]; i++) if (!strcmp(EN[i], m)) return IT[i];
    return m;
}

/* Nome italiano di una voce d'inventario. */
static const char *item_it(const char *key, char *out, size_t n)
{
    static const char *K[][2] = {
        { "leather", "cuoio" }, { "raw_hide", "pelle grezza" }, { "strips", "strisce di cuoio" }, { "planks", "tavole" },
        { "wood", "legna" }, { "dry_wood", "legna secca" }, { "charcoal", "carbone" }, { "stone", "pietra" },
        { "humus", "humus" }, { "pozione_forza", "pozione di forza" },
        { "pozione_agilita", "pozione d'agilita'" }, { "antidoto", "antidoto" }, { "bandage", "benda" },
        { "rescue_stone", "pietra del soccorso" }, { "coin", "monete" }, { "fruit_melo", "mela" },
        { "fruit_pomodoro", "pomodoro" }, { "fruit_cocomero", "cocomero" }, { "fruit_carota", "carota" },
        { "fruit_cavolo", "cavolo" }, { "fruit_pannocchia", "pannocchia" }, { "fruit_pino", "pigna" },
        { "raw_meat", "carne cruda" }, { "carne_arrosto", "carne arrosto" }, { "spiedino", "spiedino di carne e carote" },
        { "stufato", "stufato di carne e cavolo" }, { "polenta", "polenta" }, { "torta_mele", "torta di mele" },
        { "macedonia", "macedonia" }, { "zuppa_cavolo", "zuppa di cavolo" }, { "pigne_tostate", "pigne tostate" },
        { "zuppa", "zuppa di pomodoro" },
    };
    for (size_t i = 0; i < sizeof K / sizeof K[0]; i++) if (!strcmp(K[i][0], key)) { snprintf(out, n, "%s", K[i][1]); return out; }
    if (!strncmp(key, "ingot_", 6)) snprintf(out, n, "lingotto di %s", metal_it(key + 6));
    else if (!strncmp(key, "ore_", 4)) snprintf(out, n, "minerale di %s", metal_it(key + 4));
    else snprintf(out, n, "%s", key);
    return out;
}

/* "spada di acciaio bianco, livello 2, 1 gemma" */
static void item_full_name(const cn_item *it, char *out, size_t n)
{
    int k = item_kind_parse(it->kind);
    int w = snprintf(out, n, "%s di %s", k >= 0 ? KIND_IT[k] : it->kind, metal_it(it->material));
    if (w < 0 || (size_t)w >= n) return;
    w += snprintf(out + w, n - (size_t)w, ", livello %d", it->level);
    if (it->ngems > 0 && (size_t)w < n) snprintf(out + w, n - (size_t)w, it->ngems == 1 ? ", 1 gemma" : ", %d gemme", it->ngems);
}

/* Connessione per le voci che nominano oggetti della borsa (FUSE id id). */
static cnet *g_wnet;

static const cn_item *item_by_id(cnet *net, int id)
{
    for (int i = 0; net && i < cn_item_count(net); i++) if (cn_item_at(net, i)->id == id) return cn_item_at(net, i);
    return NULL;
}

/* Aumento di livello (specifica: fusione di due gemelli identici al banco): una voce "FUSE a b" per ogni coppia di
 * oggetti con stesso tipo, materiale e livello, sotto il massimo. Resta "a", preferendo quello indossato. Se non
 * ci sono coppie, la voce "NOFUSE" spiega la regola. Ritorna il nuovo numero di voci. */
static int work_add_fuse(cnet *net, char (*work)[40], int n, int max)
{
    int nit = cn_item_count(net), used[256] = { 0 }, any = 0;
    if (nit > 256) nit = 256;
    for (int i = 0; i < nit && n < max; i++) {
        const cn_item *a = cn_item_at(net, i);
        int k = item_kind_parse(a->kind);
        if (used[i] || k < 0 || a->level >= item_max_level((item_kind)k)) continue;
        for (int j = i + 1; j < nit; j++) {
            const cn_item *b = cn_item_at(net, j);
            if (used[j] || strcmp(a->kind, b->kind) || strcmp(a->material, b->material) || a->level != b->level) continue;
            used[i] = used[j] = 1;
            const cn_item *keep = b->equipped && !a->equipped ? b : a, *other = keep == a ? b : a;
            snprintf(work[n++], 40, "FUSE %d %d", keep->id, other->id);
            any = 1;
            break;
        }
    }
    if (!any && n < max) snprintf(work[n++], 40, "NOFUSE");
    return n;
}

/* Quante volte si puo' eseguire un lavoro con quello che si ha in borsa (-1: non ha senso contarlo). */
static long work_count(cnet *net, const char *cmd)
{
    char a[32], b[32];
    int ia, ib;
    long n = -1;
#define NEED(key, q) do { if ((q) > 0) { long h_ = cn_inv_qty(net, key) / (q); if (n < 0 || h_ < n) n = h_; } } while (0)
    if (sscanf(cmd, "CRAFT %31s %31s", a, b) == 2) {
        int k = item_kind_parse(a), mt = material_parse(b);
        recipe_cost rc;
        if (k < 0 || mt < 0 || recipe_cost_for((item_kind)k, (material)mt, &rc) != 0) return -1;
        char key[40];
        snprintf(key, sizeof key, "ingot_%s", material_name(recipe_ingot_material((item_kind)k, (material)mt)));
        NEED(key, rc.ingots); NEED("ingot_silver", rc.silver_ingots); NEED("strips", rc.strips);
        NEED("planks", rc.planks); NEED("leather", rc.leather);
    } else if (sscanf(cmd, "REFINE %31s", a) == 1) {
        const refine_recipe *r = refine_find(a);
        if (!r) return -1;
        NEED(r->in1, r->qty1);
        if (r->in2) NEED(r->in2, r->qty2);
    } else if (sscanf(cmd, "BUY %31s", a) == 1) {
        int pr = shop_price(a);
        if (pr > 0) NEED(COIN_ITEM, pr);
    } else if (sscanf(cmd, "FUSE %d %d", &ia, &ib) == 2) {
        const cn_item *it = item_by_id(g_wnet, ia);
        int k = it ? item_kind_parse(it->kind) : -1, mt = it ? material_parse(it->material) : -1;
        recipe_cost rc;
        n = 1;
        if (k >= 0 && mt >= 0 && !item_is_weapon(k) && k != IT_BAG && recipe_cost_for((item_kind)k, (material)mt, &rc) == 0) {
            char key[40];
            snprintf(key, sizeof key, "ingot_%s", material_name(recipe_ingot_material((item_kind)k, (material)mt)));
            NEED(key, rc.ingots); NEED("ingot_silver", rc.silver_ingots); NEED("strips", rc.strips);
            NEED("planks", rc.planks); NEED("leather", rc.leather);
            if (n > 1) n = 1;
        }
    }
#undef NEED
    return n;
}

/* Icona di una voce di lavoro. */
static void work_icon(const char *cmd, char *out, size_t n)
{
    char a[32], b[32];
    int ia, ib;
    out[0] = 0;
    if (sscanf(cmd, "CRAFT %31s %31s", a, b) == 2) snprintf(out, n, "%.15s_%.20s", a, b);
    else if (sscanf(cmd, "REFINE %31s", a) == 1 || sscanf(cmd, "BUY %31s", a) == 1) snprintf(out, n, "%s", a);
    else if (sscanf(cmd, "FUSE %d %d", &ia, &ib) == 2) {
        const cn_item *it = item_by_id(g_wnet, ia);
        if (it) snprintf(out, n, "%.15s_%.20s", it->kind, it->material);
    }
}

/* Riga leggibile di un comando di lavoro ("CRAFT sword copper" -> "forgia spada di rame"). */
static void work_label(const char *cmd, char *out, size_t n)
{
    char a[32], b[32], t[48];
    int ia, ib;
    if (sscanf(cmd, "FUSE %d %d", &ia, &ib) == 2) {
        const cn_item *it = item_by_id(g_wnet, ia);
        int k = it ? item_kind_parse(it->kind) : -1;
        if (it) snprintf(out, n, "%.16s di %.20s, liv. %d -> %d", k >= 0 ? KIND_IT[k] : it->kind, metal_it(it->material),
                         it->level % 100, (it->level + 1) % 100);
        else snprintf(out, n, "fusione");
    } else if (!strcmp(cmd, "NOFUSE")) snprintf(out, n, "nessun gemello in borsa");
    else if (sscanf(cmd, "CRAFT %31s %31s", a, b) == 2) {
        int k = item_kind_parse(a);
        snprintf(out, n, "%.20s di %.24s", k >= 0 ? KIND_IT[k] : a, metal_it(b));
    } else if (sscanf(cmd, "REFINE %31s", a) == 1) snprintf(out, n, "%s", item_it(a, t, sizeof t));
    else if (sscanf(cmd, "BUY %31s", a) == 1) snprintf(out, n, "compra %s", item_it(a, t, sizeof t));
    else snprintf(out, n, "%s", cmd);
}

typedef struct { char s[64]; uint32_t col; } pv_line;
#define PV_MAX 16
#define PV_TEXT 0xD8CCB0
#define PV_DIM 0x9A8E78
#define PV_OK 0x90D080
#define PV_NO 0xE07060
#define PV_STAT 0xE8D8A0

static void pv_add(pv_line *L, int *n, uint32_t col, const char *fmt, ...) PLAT_PRINTF(4, 5);
static void pv_add(pv_line *L, int *n, uint32_t col, const char *fmt, ...)
{
    if (*n >= PV_MAX) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(L[*n].s, sizeof L[*n].s, fmt, ap);
    va_end(ap);
    L[(*n)++].col = col;
}

static void pv_need(pv_line *L, int *n, cnet *net, const char *key, int need)
{
    char t[48];
    long have = cn_inv_qty(net, key);
    pv_add(L, n, have >= need ? PV_OK : PV_NO, "  %s  %ld/%d", item_it(key, t, sizeof t), have, need);
}

static void pv_effects(pv_line *L, int *n, const char *key)
{
    static const char *ST[BUFF_COUNT] = { "forza", "agilita'", "destrezza", "intelletto", "fortuna" };
    const consumable *c = consumable_find(key);
    if (!c) return;
    if (c->heal) pv_add(L, n, PV_STAT, "cura %d punti vita", c->heal);
    if (c->stat >= 0 && c->stat < BUFF_COUNT) pv_add(L, n, PV_STAT, "+%d %s per %d s", c->amount, ST[c->stat], c->duration_s);
    if (c->cures_dot) pv_add(L, n, PV_STAT, "cura veleno e sanguinamento");
}

static const char *station_it(const char *s)
{
    return !strcmp(s, "banco") ? "banco di lavoro" : !strcmp(s, "forno") ? "forno" : !strcmp(s, "fuoco") ? "fuoco o camino" :
           !strcmp(s, "alambicco") ? "alambicco" : s;
}

/* Anteprima di un lavoro: icona, nome e caratteristiche dell'oggetto, poi cosa serve (verde se lo hai). */
static int work_preview(cnet *net, const char *cmd, char *icon, size_t in, char *title, size_t tn, pv_line *L)
{
    int n = 0, ia, ib;
    char a[32], b[32], t[48];
    icon[0] = title[0] = 0;
    if (sscanf(cmd, "CRAFT %31s %31s", a, b) == 2) {
        int k = item_kind_parse(a), mt = material_parse(b);
        if (k < 0 || mt < 0) return 0;
        snprintf(icon, in, "%.15s_%.20s", a, b);
        snprintf(title, tn, "%s di %s", KIND_IT[k], metal_it(b));
        equip_slot sl = item_equip_slot((item_kind)k);
        if (sl != EQ_NONE) pv_add(L, &n, PV_DIM, "si indossa: %s", SLOT_IT[sl]);
        else if (k == IT_BAG) pv_add(L, &n, PV_DIM, "si indossa (al massimo 2 borse)");
        if (item_is_weapon(k)) {
            const weapon_info *wi = weapon_find(k);
            pv_add(L, &n, PV_STAT, "attacco %.1f", item_attack((item_kind)k, 1));
            if (wi->cadence_pct != 100) pv_add(L, &n, PV_TEXT, wi->cadence_pct < 100 ? "colpi piu' rapidi (%+d%%)" : "colpi piu' lenti (%+d%%)", wi->cadence_pct - 100);
            if (wi->reach > 1) pv_add(L, &n, PV_STAT, "colpisce a %d riquadri", wi->reach);
            if (wi->crit_pct > 0) pv_add(L, &n, PV_STAT, "critico +%.0f%%", wi->crit_pct);
            if (wi->pierce_pct > 0) pv_add(L, &n, PV_STAT, "ignora il %.0f%% della difesa", wi->pierce_pct);
            if (!shield_allowed_with((item_kind)k)) pv_add(L, &n, PV_DIM, "a due mani: niente scudo");
        }
        else if (k == IT_BAG) {
            pv_add(L, &n, PV_STAT, "posti in borsa %d", bag_slots(1, 0));
            pv_add(L, &n, PV_STAT, "peso portato -%.0f%%", bag_weight_reduction_pct(1));
        } else pv_add(L, &n, PV_STAT, "difesa %.1f", item_defense((item_kind)k, (material)mt, 1));
        pv_add(L, &n, PV_TEXT, "peso %.1f", item_weight((item_kind)k, (material)mt));
        int gs = gem_slots((material)mt, 1);
        if (gs > 0) pv_add(L, &n, PV_TEXT, "incastonature %d", gs);
        pv_add(L, &n, PV_TEXT, "livello massimo %d (fondendo i gemelli)", item_max_level((item_kind)k));
        recipe_cost rc;
        if (recipe_cost_for((item_kind)k, (material)mt, &rc) == 0) {
            pv_add(L, &n, PV_DIM, "serve, al banco di lavoro:");
            char key[40];
            snprintf(key, sizeof key, "ingot_%s", material_name(recipe_ingot_material((item_kind)k, (material)mt)));
            if (rc.ingots) pv_need(L, &n, net, key, rc.ingots);
            if (rc.silver_ingots) pv_need(L, &n, net, "ingot_silver", rc.silver_ingots);
            if (rc.strips) pv_need(L, &n, net, "strips", rc.strips);
            if (rc.planks) pv_need(L, &n, net, "planks", rc.planks);
            if (rc.leather) pv_need(L, &n, net, "leather", rc.leather);
        }
    } else if (sscanf(cmd, "FUSE %d %d", &ia, &ib) == 2) {
        const cn_item *it = item_by_id(net, ia);
        int k = it ? item_kind_parse(it->kind) : -1, mt = it ? material_parse(it->material) : -1;
        if (k < 0 || mt < 0) return 0;
        int lv = it->level;
        snprintf(icon, in, "%.15s_%.20s", it->kind, it->material);
        snprintf(title, tn, "%s di %s", KIND_IT[k], metal_it(it->material));
        pv_add(L, &n, PV_STAT, "livello %d -> %d  (massimo %d)", lv, lv + 1, item_max_level((item_kind)k));
        if (item_is_weapon(k))
            pv_add(L, &n, PV_STAT, "attacco %.1f -> %.1f", item_attack((item_kind)k, lv), item_attack((item_kind)k, lv + 1));
        else if (k == IT_BAG) {
            pv_add(L, &n, PV_STAT, "posti in borsa %d -> %d", bag_slots(lv, 0), bag_slots(lv + 1, 0));
            if (bag_weight_reduction_pct(lv + 1) > 0)
                pv_add(L, &n, PV_STAT, "peso portato -%.1f%% -> -%.1f%%", bag_weight_reduction_pct(lv), bag_weight_reduction_pct(lv + 1));
        } else pv_add(L, &n, PV_STAT, "difesa %.1f -> %.1f", item_defense((item_kind)k, (material)mt, lv),
                      item_defense((item_kind)k, (material)mt, lv + 1));
        int g0 = item_stone_slots((item_kind)k, (material)mt, lv), g1 = item_stone_slots((item_kind)k, (material)mt, lv + 1);
        if (g1 > 0) pv_add(L, &n, PV_TEXT, "incastonature %d -> %d", g0, g1);
        const cn_item *tw = item_by_id(net, ib);
        if (it->ngems + (tw ? tw->ngems : 0) > 0) pv_add(L, &n, PV_DIM, "le gemme dei due pezzi restano incastonate");
        if (it->equipped) pv_add(L, &n, PV_DIM, "resta indossato");
        pv_add(L, &n, PV_DIM, "serve, al banco di lavoro:");
        pv_add(L, &n, PV_OK, "  il gemello identico (livello %d)  1/1", lv);
        recipe_cost rc;
        if (!item_is_weapon(k) && k != IT_BAG && recipe_cost_for((item_kind)k, (material)mt, &rc) == 0) {
            char key[40];
            snprintf(key, sizeof key, "ingot_%s", material_name(recipe_ingot_material((item_kind)k, (material)mt)));
            if (rc.ingots) pv_need(L, &n, net, key, rc.ingots);
            if (rc.silver_ingots) pv_need(L, &n, net, "ingot_silver", rc.silver_ingots);
            if (rc.strips) pv_need(L, &n, net, "strips", rc.strips);
            if (rc.planks) pv_need(L, &n, net, "planks", rc.planks);
            if (rc.leather) pv_need(L, &n, net, "leather", rc.leather);
        }
    } else if (!strcmp(cmd, "NOFUSE")) {
        snprintf(title, tn, "aumento di livello");
        pv_add(L, &n, PV_TEXT, "un oggetto sale di livello (fino al 5)");
        pv_add(L, &n, PV_TEXT, "fondendolo con un gemello identico:");
        pv_add(L, &n, PV_TEXT, "stesso tipo, materiale e livello.");
        pv_add(L, &n, PV_TEXT, "Due pezzi di livello 1 danno il livello 2,");
        pv_add(L, &n, PV_TEXT, "due di livello 2 il livello 3, e cosi' via.");
        pv_add(L, &n, PV_DIM, "Armature e scudi chiedono di nuovo i");
        pv_add(L, &n, PV_DIM, "materiali della ricetta; si fa al banco.");
        pv_add(L, &n, PV_NO, "In borsa non hai due pezzi gemelli.");
    } else if (sscanf(cmd, "REFINE %31s", a) == 1) {
        const refine_recipe *r = refine_find(a);
        if (!r) return 0;
        snprintf(icon, in, "%s", a);
        snprintf(title, tn, "%s", item_it(a, t, sizeof t));
        if (r->out_qty > 1) pv_add(L, &n, PV_STAT, "se ne ottengono %d", r->out_qty);
        pv_effects(L, &n, a);
        pv_add(L, &n, PV_DIM, "serve, vicino a: %s", station_it(r->station));
        pv_need(L, &n, net, r->in1, r->qty1);
        if (r->in2) pv_need(L, &n, net, r->in2, r->qty2);
    } else if (sscanf(cmd, "BUY %31s", a) == 1) {
        snprintf(icon, in, "%s", a);
        snprintf(title, tn, "%s", item_it(a, t, sizeof t));
        pv_effects(L, &n, a);
        if (!strcmp(a, "rescue_stone")) pv_add(L, &n, PV_STAT, "rialza chi e' inabile");
        pv_add(L, &n, PV_DIM, "dal mercante:");
        pv_need(L, &n, net, COIN_ITEM, shop_price(a));
    }
    return n;
}

/* ------------------------------------------------------------------ elenchi ad albero
 * Le voci (foglie) hanno un gruppo e un sottogruppo facoltativo; i gruppi si aprono e chiudono con invio o con
 * destra/sinistra. Lo stato aperto/chiuso resta finche' il client e' acceso. */
#define TREE_MAX 320
typedef struct { const char *g1, *g2; int rank, order, ref, dim; uint32_t col; char label[64], icon[40]; } tree_leaf;
typedef struct { int group, depth, ref, count, open, dim; uint32_t col; char label[64], key[64], icon[40]; } tree_row;

/* Colore del nome per fascia di materiale: comuni avorio, leghe azzurro, preziosi giallo, acciai pregiati oro. */
static uint32_t mat_color(const char *m)
{
    int k = material_parse(m);
    switch (k) {
    case MAT_BRASS: case MAT_STEEL: return 0x8CA8F0;
    case MAT_SILVER: case MAT_GOLD: return 0xE8D060;
    case MAT_WHITE_STEEL: case MAT_PRECIOUS_STEEL: return 0xD89848;
    default: return 0;
    }
}
typedef struct { char open[64][64]; int nopen; } tree_state;
static tree_state g_work_tree, g_bag_tree;

static int tree_is_open(const tree_state *t, const char *key)
{
    for (int i = 0; i < t->nopen; i++) if (!strcmp(t->open[i], key)) return 1;
    return 0;
}

static void tree_toggle(tree_state *t, const char *key)
{
    for (int i = 0; i < t->nopen; i++)
        if (!strcmp(t->open[i], key)) { memmove(t->open[i], t->open[i + 1], (size_t)(t->nopen - i - 1) * 64); t->nopen--; return; }
    if (t->nopen < 64) snprintf(t->open[t->nopen++], 64, "%s", key);
}

static int leaf_cmp(const void *a, const void *b)
{
    const tree_leaf *x = a, *y = b;
    return x->rank != y->rank ? x->rank - y->rank : x->order - y->order;
}

/* Righe visibili: intestazioni dei gruppi (con il numero di voci) e foglie dei gruppi aperti. */
static int tree_build(tree_leaf *L, int n, const tree_state *st, tree_row *out, int max)
{
    for (int i = 0; i < n; i++) L[i].order = i;
    qsort(L, (size_t)n, sizeof *L, leaf_cmp);
    int k = 0;
    const char *cur1 = NULL, *cur2 = NULL;
    for (int i = 0; i < n && k < max; i++) {
        if (!cur1 || strcmp(cur1, L[i].g1)) {                   /* nuovo gruppo */
            cur1 = L[i].g1; cur2 = NULL;
            tree_row *r = &out[k++];
            memset(r, 0, sizeof *r);
            r->group = 1; r->ref = -1;
            snprintf(r->key, sizeof r->key, "%s", cur1);
            snprintf(r->label, sizeof r->label, "%s", cur1);
            for (int j = i; j < n && !strcmp(L[j].g1, cur1); j++) r->count++;
            r->open = tree_is_open(st, r->key);
        }
        if (!tree_is_open(st, cur1)) continue;
        int depth = 1;
        if (L[i].g2) {
            char key[64];
            snprintf(key, sizeof key, "%.30s/%.30s", cur1, L[i].g2);
            if ((!cur2 || strcmp(cur2, L[i].g2)) && k < max) {   /* nuovo sottogruppo */
                cur2 = L[i].g2;
                tree_row *r = &out[k++];
                memset(r, 0, sizeof *r);
                r->group = 1; r->depth = 1; r->ref = -1;
                snprintf(r->key, sizeof r->key, "%s", key);
                snprintf(r->label, sizeof r->label, "%s", cur2);
                for (int j = i; j < n && !strcmp(L[j].g1, cur1) && L[j].g2 && !strcmp(L[j].g2, cur2); j++) r->count++;
                r->open = tree_is_open(st, key);
            }
            if (!tree_is_open(st, key)) continue;
            depth = 2;
        }
        if (k >= max) break;
        tree_row *r = &out[k++];
        memset(r, 0, sizeof *r);
        r->depth = depth; r->ref = L[i].ref; r->dim = L[i].dim; r->col = L[i].col;
        snprintf(r->label, sizeof r->label, "%s", L[i].label);
        snprintf(r->icon, sizeof r->icon, "%s", L[i].icon);
    }
    return k;
}

/* Tasti su un elenco ad albero: ritorna l'indice della foglia scelta con invio (ref), -1 altrimenti. */
static int tree_key(tree_state *st, tree_row *R, int nr, int *sel, int act, int ok)
{
    if (nr <= 0) { *sel = 0; return -1; }
    if (*sel >= nr) *sel = nr - 1;
    tree_row *r = &R[*sel];
    if (act == ACT_UP && *sel > 0) (*sel)--;
    else if (act == ACT_DOWN && *sel + 1 < nr) (*sel)++;
    else if (act == ACT_RIGHT && r->group && !r->open) tree_toggle(st, r->key);
    else if (act == ACT_LEFT) {
        if (r->group && r->open) tree_toggle(st, r->key);
        else for (int i = *sel - 1; i >= 0; i--) if (R[i].group && R[i].depth < r->depth) { *sel = i; break; }   /* al padre */
    } else if (ok) {
        if (r->group) tree_toggle(st, r->key);
        else return r->ref;
    }
    return -1;
}

/* Disegna le righe visibili da y per h pixel, larghezza w. Le foglie con icona hanno righe piu' alte. */
#define TREE_RH 8
#define TREE_RH_ICON 11
static int tree_row_h(const tree_row *r) { return !r->group && r->icon[0] && g_small_sz ? TREE_RH_ICON : TREE_RH; }

static void tree_draw(gfx_image *scr, const tree_row *R, int nr, int sel, int x, int y, int w, int h)
{
    /* prima riga: la selezione resta visibile, calcolando le altezze vere delle righe */
    int first = 0, acc = 0;
    if (sel >= 0 && sel < nr) {
        first = sel;
        acc = tree_row_h(&R[sel]);
        while (first > 0 && acc + tree_row_h(&R[first - 1]) <= h - h / 3) acc += tree_row_h(&R[--first]);
        int tail = 0;                                           /* in fondo all'elenco: si riempie il pannello */
        for (int i = first; i < nr; i++) tail += tree_row_h(&R[i]);
        while (first > 0 && tail + tree_row_h(&R[first - 1]) <= h) tail += tree_row_h(&R[--first]);
    }
    char b[96];
    for (int i = first, ly = y; i < nr; i++) {
        const tree_row *r = &R[i];
        int rh = tree_row_h(r);
        if (ly + rh > y + h) break;
        int ix = x + 4 + r->depth * 8, ty = ly + (rh - TREE_RH) / 2;
        if (i == sel) gfx_select_bar(scr, x, ly - 1, w, rh);
        if (r->group) {
            snprintf(b, sizeof b, "%s %s  (%d)", r->open ? "-" : "+", r->label, r->count);
            gfx_text(scr, ix, ty, b, r->depth == 0 ? 0xE8C878 : 0xD8B880, 1);
        } else {
            int tx = ix + 2;
            if (rh == TREE_RH_ICON) { ui_icon_small(tx, ly - 1, r->icon); tx += g_small_sz / g_ui + 3; }
            gfx_text(scr, tx, ty, r->label, r->dim ? (i == sel ? 0xA89C88 : 0x7C7264) : r->col ? r->col :
                     i == sel ? 0xFFF0C0 : 0xD8CCB0, 1);
        }
        ly += rh;
    }
}

/* Albero dei lavori: armature per materiale, armi, borse, materie prime, cibo e pozioni, mercante. */
static const char *MAT_GROUP[MAT_COUNT] = { "Armature di rame", "Armature di zinco", "Armature di piombo",
    "Armature di ottone", "Armature d'acciaio", "Armature d'argento", "Armature d'oro", "Armature d'acciaio bianco",
    "Armature d'acciaio prezioso", "Armature di cuoio" };
static const int MAT_RANK[MAT_COUNT] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0 };   /* il cuoio per primo */

static const char *weapon_group(int k)
{
    return k == IT_AXE ? "Asce" : k == IT_MACE ? "Mazze" : k == IT_DAGGER ? "Pugnali" : k == IT_SPEAR ? "Lance" : "Spade";
}

static int work_tree(char (*work)[40], int nwork, tree_row *R, int max)
{
    static tree_leaf L[TREE_MAX];
    int n = 0;
    char a[32], b2[32];
    for (int i = 0; i < nwork && n < TREE_MAX; i++) {
        tree_leaf *l = &L[n];
        memset(l, 0, sizeof *l);
        l->ref = i;
        work_label(work[i], l->label, sizeof l->label);
        work_icon(work[i], l->icon, sizeof l->icon);
        long cnt = work_count(g_wnet, work[i]);
        if (cnt >= 0 && strncmp(work[i], "FUSE", 4)) {              /* quante se ne possono fare */
            size_t ll = strlen(l->label);
            snprintf(l->label + ll, sizeof l->label - ll, "  [%ld]", cnt > 999 ? 999 : cnt);
        }
        l->dim = cnt == 0;
        if (sscanf(work[i], "CRAFT %31s %31s", a, b2) == 2) {
            int k = item_kind_parse(a), m = material_parse(b2);
            l->col = mat_color(b2);
            if (item_is_weapon(k)) { l->g1 = "Armi"; l->g2 = weapon_group(k); l->rank = 200 + k; }
            else if (k == IT_SHIELD) { l->g1 = "Armi"; l->g2 = "Scudi"; l->rank = 290; }
            else if (k == IT_BAG) { l->g1 = "Borse"; l->rank = 300; }
            else { l->g1 = "Armature"; l->g2 = m >= 0 ? MAT_GROUP[m] : "Altre"; l->rank = 100 + (m >= 0 ? MAT_RANK[m] : 50); }
        } else if (sscanf(work[i], "REFINE %31s", a) == 1) {
            if (!strncmp(a, "ingot_", 6) || !strcmp(a, "charcoal")) { l->g1 = "Materie prime"; l->g2 = "Lingotti e fusione"; l->rank = 401; }
            else if (refine_find(a) && !strcmp(refine_find(a)->station, "fuoco")) { l->g1 = "Cucina"; l->rank = 500; }
            else if (refine_find(a) && !strcmp(refine_find(a)->station, "alambicco")) { l->g1 = "Pozioni"; l->rank = 510; }
            else { l->g1 = "Materie prime"; l->g2 = "Pelli e legno"; l->rank = 400; }
        } else if (!strncmp(work[i], "FUSE", 4) || !strcmp(work[i], "NOFUSE")) { l->g1 = "Aumento di livello"; l->rank = 50; }
        else { l->g1 = "Dal mercante"; l->rank = 600; }
        n++;
    }
    return tree_build(L, n, &g_work_tree, R, max);
}

/* Albero della borsa: indossati, armature, armi, borse, poi le voci d'inventario per categoria. */
static int bag_tree(cnet *net, tree_row *R, int max)
{
    static tree_leaf L[TREE_MAX];
    int n = 0, ninv = cn_inv_count(net);
    char nm[64];
    for (int e = 0; e < ninv && n < TREE_MAX; e++) {
        long q;
        const char *key = cn_inv_at(net, e, &q);
        tree_leaf *l = &L[n++];
        memset(l, 0, sizeof *l);
        l->ref = e;
        snprintf(l->label, sizeof l->label, "%.48s  x%ld", item_it(key, nm, sizeof nm), q);
        snprintf(l->icon, sizeof l->icon, "%s", key);
        if (!strncmp(key, "ingot_", 6) || !strncmp(key, "ore_", 4)) { l->g1 = "Materie prime"; l->g2 = "Lingotti e minerali"; l->rank = 401; }
        else if (!strncmp(key, "pozione", 7) || !strcmp(key, "antidoto") || !strcmp(key, "bandage")) { l->g1 = "Pozioni e cure"; l->rank = 505; }
        else if (consumable_find(key)) { l->g1 = "Cibo"; l->rank = 500; }
        else if (!strncmp(key, "seed", 4) || strstr(key, "seme")) { l->g1 = "Semi"; l->rank = 510; }
        else if (!strncmp(key, "gem", 3)) { l->g1 = "Gemme"; l->rank = 520; }
        else if (!strcmp(key, COIN_ITEM) || !strcmp(key, "rescue_stone")) { l->g1 = "Varie"; l->rank = 600; }
        else { l->g1 = "Materie prime"; l->g2 = "Pelli, legno e pietra"; l->rank = 400; }
    }
    for (int i = 0; i < cn_item_count(net) && n < TREE_MAX; i++) {
        const cn_item *it = cn_item_at(net, i);
        tree_leaf *l = &L[n++];
        memset(l, 0, sizeof *l);
        l->ref = ninv + i;
        item_full_name(it, l->label, sizeof l->label);
        snprintf(l->icon, sizeof l->icon, "%.15s_%.20s", it->kind, it->material);
        l->col = mat_color(it->material);
        int k = item_kind_parse(it->kind), m = material_parse(it->material);
        if (it->equipped) { l->g1 = "Indossati"; l->rank = 0; }
        else if (item_is_weapon(k) || k == IT_SHIELD) { l->g1 = "Armi"; l->rank = 200; }
        else if (k == IT_BAG) { l->g1 = "Borse"; l->rank = 300; }
        else { l->g1 = "Armature"; l->g2 = m >= 0 ? MAT_GROUP[m] : "Altre"; l->rank = 100 + (m >= 0 ? MAT_RANK[m] : 50); }
    }
    if (!g_bag_tree.nopen) tree_toggle(&g_bag_tree, "Indossati");   /* all'inizio si vedono gli indossati */
    return tree_build(L, n, &g_bag_tree, R, max);
}

static void draw_work(gfx_image *scr, cnet *net, char (*work)[40], int n, int sel)
{
    int w = 420, x = g_hud_w / 2 - w / 2, y = 12, h = g_hud_h - 52, lw = 170;
    gfx_panel(scr, x, y, w, h);
    ui_head(scr, x + 6, y + 4, "Lavora");
    gfx_fill_argb(scr, x + 4, y + 13, w - 8, 1, 0xFF5A4226);
    gfx_fill_argb(scr, x + lw + 4, y + 16, 1, h - 30, 0xFF5A4226);           /* separatore elenco | anteprima */
    char b[64];
    static tree_row R[TREE_MAX];
    int nr = work_tree(work, n, R, TREE_MAX);
    if (sel >= nr) sel = nr - 1;
    tree_draw(scr, R, nr, sel, x + 4, y + 18, lw - 2, h - 34);
    if (sel >= 0 && sel < nr && R[sel].group) {                 /* gruppo: cosa contiene */
        int px = x + lw + 12, py = y + 18;
        gfx_text(scr, px, py + 4, R[sel].label, 0xE8C878, 1);
        snprintf(b, sizeof b, "%d voci", R[sel].count);
        gfx_text(scr, px, py + 16, b, PV_DIM, 1);
        gfx_text(scr, px, py + 30, R[sel].open ? "invio o sinistra: chiudi il gruppo" : "invio o destra: apri il gruppo",
                 0x9090B0, 1);
    }
    if (sel >= 0 && sel < nr && !R[sel].group) {
        sel = R[sel].ref;
        pv_line L[PV_MAX];
        char icon[48], title[64];
        int nl = work_preview(net, work[sel], icon, sizeof icon, title, sizeof title, L);
        int px = x + lw + 12, py = y + 18;
        gfx_fill_argb(scr, px - 1, py - 1, 36, 36, 0xFF5A4226);              /* casella dell'icona */
        gfx_fill_argb(scr, px, py, 34, 34, 0xFF0C0907);
        ui_icon(px + 1, py + 1, icon);
        gfx_text(scr, px + 42, py + 6, title, 0xE8C878, 1);
        const char *verb = !strncmp(work[sel], "CRAFT", 5) ? "forgiare" : !strncmp(work[sel], "BUY", 3) ? "comprare" :
                           !strncmp(work[sel], "FUSE", 4) ? "fondere i gemelli" : "preparare";
        snprintf(b, sizeof b, "invio: %s", verb);
        if (strcmp(work[sel], "NOFUSE")) gfx_text(scr, px + 42, py + 18, b, 0x9090B0, 1);
        long cnt = work_count(net, work[sel]);
        if (cnt >= 0 && strncmp(work[sel], "FUSE", 4)) {
            snprintf(b, sizeof b, cnt == 0 ? "con quello che hai: nessuno" : cnt == 1 ? "con quello che hai: 1" :
                     "con quello che hai: %ld", cnt);
            gfx_text(scr, px + 42, py + 28, b, cnt ? PV_OK : PV_NO, 1);
        }
        int ty = py + 42;
        for (int i = 0; i < nl; i++, ty += 9) gfx_text(scr, px, ty, L[i].s, L[i].col, 1);
    }
    gfx_text(scr, x + 6, y + h - 11, "su/giu': scegli   invio: apri o esegui   sinistra/destra: chiudi/apri   esc: esci", 0x9090B0, 1);
}

/* Apre il pannello di un'azione-scorciatoia; ritorna lo stato dell'interfaccia. */
static int open_panel(int act, cnet *net)
{
    switch (act) {
    case ACT_BAG:   cn_request_inventory(net); return UI_INVENTORY;
    case ACT_EQUIP: cn_request_inventory(net); return UI_EQUIP;
    case ACT_WORK:  cn_request_inventory(net); return UI_WORK;
    case ACT_PARTY: cn_request_npcs(net); return UI_NPC;
    case ACT_PROPS: cn_request_props(net); cn_request_npcs(net); return UI_PROPS;
    default:        return UI_GAME;
    }
}
static int panel_of(int act)
{
    return act == ACT_BAG ? UI_INVENTORY : act == ACT_EQUIP ? UI_EQUIP : act == ACT_WORK ? UI_WORK :
           act == ACT_PARTY ? UI_NPC : act == ACT_PROPS ? UI_PROPS : -1;
}
#define WORK_MAX 224
#define ACT_MAX 24
/* Righe in fondo all'elenco dei compagni: nuovi NPG (comando senza il nome, chiesto nel campo di testo). */
static const char *HIRE_LABEL[3] = { "+ assolda mercenario", "+ compra schiavo", "+ costruisci golem" };
static const char *HIRE_CMD[3] = { "HIRE mercenary", "HIRE slave", "HIRE golem" };

/* Campo di testo modale: il comando inviato e' "prefisso testo". */
typedef struct { int open; char prompt[40], prefix[200], buf[100]; int len, free_text; } textbox;

static void textbox_open(textbox *t, const char *prompt, const char *prefix)
{
    memset(t, 0, sizeof *t);
    t->open = 1;
    snprintf(t->prompt, sizeof t->prompt, "%s", prompt);
    snprintf(t->prefix, sizeof t->prefix, "%s", prefix);
}

/* Ritorna 1 quando il testo e' confermato (comando in out). Nomi: lettere, cifre e '_' come vuole il server. */
static int textbox_event(textbox *t, const plat_event *ev, char *out, size_t n)
{
    if (ev->type == PLAT_EV_CHAR) {
        int ch = ev->key;
        int maxlen = t->free_text ? (int)sizeof t->buf - 1 : 23;   /* nomi: al massimo 23 come vuole il server */
        if (t->len < maxlen && (t->free_text ? ch > 32 && ch < 127 :
                                ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_'))) {
            t->buf[t->len++] = (char)ch;
            t->buf[t->len] = 0;
        }
    } else if (ev->type == PLAT_EV_KEY_DOWN) {
        if (ev->key == PLAT_KEY_BACKSPACE && t->len > 0) t->buf[--t->len] = 0;
        else if (ev->key == PLAT_KEY_ESC) t->open = 0;
        else if (ev->key == PLAT_KEY_RETURN && t->len > 0) {
            snprintf(out, n, "%s %s", t->prefix, t->buf);
            t->open = 0;
            return 1;
        }
    }
    return 0;
}

static void draw_textbox(gfx_image *scr, const textbox *t)
{
    int w = 200, x = g_hud_w / 2 - w / 2, y = g_hud_h / 2 - 12;
    gfx_panel(scr, x, y, w, 24);
    gfx_text(scr, x + 4, y + 3, t->prompt, 0xE8C878, 1);
    gfx_fill_rect(scr, x + 4, y + 11, w - 8, 9, 0x101018);
    char b[sizeof t->buf + 2];
    snprintf(b, sizeof b, "%s_", t->buf);
    const char *show = b;                          /* testo lungo: si vede la parte finale */
    while (gfx_text_width(show, 1) > w - 12) show++;
    gfx_text(scr, x + 6, y + 13, show, 0xFFFFFF, 1);
}

static void draw_main_menu(gfx_image *scr, int sel, const input_map *keys)
{
    int w = 130, x = g_hud_w / 2 - w / 2, y = g_hud_h / 2 - 50;
    gfx_panel(scr, x, y, w, 18 + MAIN_N * 10);   /* MAIN_N voci da 10 pixel */
    ui_head(scr, x + 4, y + 3, "Menu");
    for (int i = 0; i < MAIN_N; i++) {
        int ly = y + 15 + i * 10;
        if (i == sel) gfx_select_bar(scr, x + 2, ly - 1, w - 4, 8);
        gfx_text(scr, x + 6, ly, MAIN_MENU[i], i == MM_QUIT ? 0xFFA0A0 : 0xD8CCB0, 1);
        char k[16] = "";
        if (i < 5) input_first_key(keys, (input_action)MAIN_ACT[i], k, sizeof k);
        else if (i == MM_BACK) snprintf(k, sizeof k, "Esc");
        if (k[0]) gfx_text(scr, x + w - 6 - 6 * (int)strlen(k), ly, k, 0xA0A0C0, 1);
    }
}

/* Direzione dal centro dello schermo (dove sta il personaggio) verso il puntatore. */
static int dir_from_pointer(int x, int y)
{
    int dx = x - g_scr_w / 2, dy = y - g_scr_h / 2;
    if (abs(dx) >= abs(dy)) return dx >= 0 ? LG_DIR_RIGHT : LG_DIR_LEFT;
    return dy >= 0 ? LG_DIR_DOWN : LG_DIR_UP;
}

/* Prima riga visibile di un elenco scorrevole perche' la voce scelta resti a vista. */
static int list_first(int sel, int rows) { return sel < rows ? 0 : sel - rows + 1; }

static void draw_inventory(gfx_image *scr, cnet *net, int sel, int facing)
{
    char b[80];
    int w = 200, x = g_hud_w - w - 2, y = 12, h = g_hud_h - 52;
    gfx_panel(scr, x, y, w, h);
    ui_head(scr, x + 6, y + 4, "Borsa");
    int ly = y + 17, bl, used, cap, stones;
    double red;
    if (cn_bag(net, &bl, &used, &cap, &red, &stones) == 0) {
        int nb = cn_bags_worn(net);
        if (nb > 0) snprintf(b, sizeof b, "posti %d su %d (tasche e %d %s)", used, cap, nb, nb == 1 ? "borsa" : "borse");
        else snprintf(b, sizeof b, "solo tasche: posti %d su %d", used, cap);
        gfx_text(scr, x + 6, ly, b, 0xA0C890, 1);
        ly += 8;
    }
    double wt, wcap, bonus;
    if (cn_load(net, &wt, &wcap, &bonus) == 0) {
        snprintf(b, sizeof b, "peso portato %.0f su %.0f", wt, wcap);
        gfx_text(scr, x + 6, ly, b, 0xA0C890, 1);
        ly += 8;
    }
    double att, def;
    if (cn_arms(net, &att, &def) == 0) {
        snprintf(b, sizeof b, "attacco %.1f   difesa %.1f", att, def);
        gfx_text(scr, x + 6, ly, b, 0xA0C890, 1);
        ly += 8;
    }
    gfx_fill_argb(scr, x + 4, ly, w - 8, 1, 0xFF5A4226);
    ly += 4;
    static tree_row R[TREE_MAX];
    int nr = bag_tree(net, R, TREE_MAX);
    if (sel >= nr) sel = nr - 1;
    tree_draw(scr, R, nr, sel, x + 3, ly, w - 6, y + h - 20 - ly);
    if (sel < 0 || sel >= nr || R[sel].group) {
        gfx_text(scr, x + 6, y + h - 11, "invio: apri/chiudi   esc: chiudi", 0x9090B0, 1);
        return;
    }
    sel = R[sel].ref;
    char cmd[64];
    if (cn_entry_command(net, sel, facing, cmd, sizeof cmd)) {
        static const char *V[][2] = { { "UNEQUIP", "togli" }, { "EQUIP", "indossa" }, { "USE", "usa" },
                                      { "SOW", "semina davanti a te" }, { "CUTGEM", "taglia la gemma" } };
        const char *verb = "esegui";
        for (size_t i = 0; i < sizeof V / sizeof V[0]; i++)
            if (!strncmp(cmd, V[i][0], strlen(V[i][0])) && cmd[strlen(V[i][0])] == ' ') { verb = V[i][1]; break; }
        snprintf(b, sizeof b, "invio: %s   esc: chiudi", verb);
        gfx_text(scr, x + 6, y + h - 11, b, 0x9090B0, 1);
    }
}

static void draw_list(gfx_image *scr, const char *title, char (*items)[40], int n, int sel)
{
    int x = g_hud_w - 130, y = 12, h = g_hud_h - 52;
    gfx_panel(scr, x, y, 128, h);
    ui_head(scr, x + 4, y + 3, title);
    int ly = y + 17, rows = (h - 22) / 8, first = list_first(sel, rows);
    for (int i = first; i < n && i < first + rows; i++, ly += 8) {
        if (i == sel) gfx_select_bar(scr, x + 3, ly - 1, 122, 8);
        gfx_text(scr, x + 4, ly, items[i], 0xD8CCB0, 1);
    }
}

/* Righe del menu compagni: un NPG per riga, poi le tre righe per assoldare. */
static int npc_rows(cnet *net, char (*rows)[40], int max)
{
    int n = 0;
    for (int i = 0; i < cn_npc_count(net) && n < max; i++) {
        const cn_npc *p = cn_npc_at(net, i);
        snprintf(rows[n++], 40, "%.10s %.4s %3.0f%% %.4s %s", p->name, p->type, p->loyalty,
                 p->task[0] ? p->task : "none", p->follow ? "seg" : "");
    }
    for (int i = 0; i < 3 && n < max; i++) snprintf(rows[n++], 40, "%s", HIRE_LABEL[i]);
    return n;
}

static int prop_rows(cnet *net, char (*rows)[40], int max)
{
    int n = 0;
    for (int i = 0; i < cn_prop_count(net) && n < max; i++) {
        const cn_prop *p = cn_prop_at(net, i);
        snprintf(rows[n++], 40, "%d %.14s %s%s", p->id, p->name, p->mine ? "tua" : "chiave",
                 p->guardian_npc ? " guardia" : "");
    }
    return n;
}

/* Oggetti del mondo disegnati (props.bmp, scripts/genart.py): celle larghe un riquadro e alte due, base in
 * fondo. Senza il foglio (o con riquadri di altra misura) restano i rettangoli segnaposto. */
enum { PR_ROCK, PR_RUBBLE, PR_STUMP, PR_DEADTREE, PR_HUMUS, PR_SACK, PR_PLANT0, PR_PLANT1, PR_PLANT2,
       PR_SAPLING, PR_OLDTREE, PR_COUNT };
static gfx_image *g_props;

static void prop_draw(gfx_image *scr, int px, int py, int cell)
{
    gfx_blit(scr, px, py - g_tile, g_props, cell * g_tile, 0, g_tile, 2 * g_tile);
}

/* Fogli dedicati per i mob (maps/mob_<tipo>.bmp), caricati alla prima apparizione; altrimenti il corpo tinto. */
#define MOB_SHEETS 16
static sprite_sheet *sheet_frames(sprite_sheet *s);
static struct { char kind[16]; sprite_sheet *s; } g_mob_sheet[MOB_SHEETS];

static const sprite_sheet *mob_sheet(const char *assets, const char *kind, const sprite_sheet *fallback)
{
    int i;
    for (i = 0; i < MOB_SHEETS && g_mob_sheet[i].kind[0]; i++)
        if (!strcmp(g_mob_sheet[i].kind, kind)) return g_mob_sheet[i].s ? g_mob_sheet[i].s : fallback;
    if (i == MOB_SHEETS) return fallback;
    char path[300];
    snprintf(g_mob_sheet[i].kind, sizeof g_mob_sheet[i].kind, "%.15s", kind);
    snprintf(path, sizeof path, "%s/maps/mob_%.15s.bmp", assets, kind);
    g_mob_sheet[i].s = sheet_frames(sprite_load_meta(path, fallback->fw, fallback->fh, 3));   /* 5 frame: attacco */
    return g_mob_sheet[i].s ? g_mob_sheet[i].s : fallback;
}

/* Gente del paese con un foglio proprio (npc_locandiere.bmp, npc_cameriera.bmp); gli altri NPG: foglio comune. */
static const sprite_sheet *folk_sheet(const char *assets, const char *name, const sprite_sheet *fallback)
{
    static const char *const N[] = { "npc_locandiere", "npc_cameriera" };
    enum { NF = sizeof N / sizeof N[0] };
    static sprite_sheet *sh[NF];
    static int tried[NF];
    for (int i = 0; i < NF; i++) {
        if (strcmp(name, N[i])) continue;
        if (!tried[i]) {
            char path[300];
            tried[i] = 1;
            snprintf(path, sizeof path, "%s/maps/%s.bmp", assets, N[i]);
            sh[i] = sheet_frames(sprite_load_meta(path, fallback->fw, fallback->fh, 3));
        }
        return sh[i] ? sh[i] : fallback;
    }
    return fallback;
}

/* Piante visibili: disegno per stadio (o quadratino colorato senza props.bmp). */
static void draw_plants(gfx_image *scr, cnet *net, int cam_x, int cam_y)
{
    static const uint32_t COL[3] = { 0x40C040, 0xE04040, 0x8A6A30 };
    int x0 = cam_x / g_tile - 1, y0 = cam_y / g_tile - 1;
    for (int gy = y0; gy <= y0 + g_scr_h / g_tile + 2; gy++)
        for (int gx = x0; gx <= x0 + g_scr_w / g_tile + 2; gx++) {
            char sp[24];
            int st;
            int px = gx * g_tile - cam_x, py = gy * g_tile - cam_y;
            const cn_res *r = cn_res_at(net, gx, gy);
            if (r) {
                /* roccia grigia; albero: ceppo se tagliato, legno secco, humus; segno per secolari e millenari */
                int rock = !strcmp(r->kind, "roccia");
                if (g_props) {
                    int cell = rock ? (r->present ? PR_ROCK : PR_RUBBLE) : !r->present ? PR_STUMP :
                               r->stage == 1 ? PR_DEADTREE : r->stage == 2 ? PR_HUMUS :
                               r->stage >= 3 ? PR_OLDTREE : PR_SAPLING;
                    prop_draw(scr, px, py, cell);
                    if (r->present && r->stage >= 3) gfx_text(scr, px + P(2), py + P(2), r->stage == 3 ? "*" : "**", 0xE8C878, g_ui);
                } else if (!r->present) gfx_fill_rect(scr, px + P(12), py + P(20), P(8), P(6), rock ? 0x606060 : 0x5A3A1A);
                else if (rock) gfx_fill_rect(scr, px + P(6), py + P(10), P(20), P(16), 0x909090);
                else if (r->stage == 1) gfx_fill_rect(scr, px + P(10), py + P(8), P(12), P(18), 0xA08050);
                else if (r->stage == 2) gfx_fill_rect(scr, px + P(6), py + P(20), P(20), P(8), 0x3A2A10);
                else if (r->stage >= 3) gfx_text(scr, px + P(2), py + P(2), r->stage == 3 ? "*" : "**", 0xE8C878, g_ui);
            }
            if (cn_ground_at(net, gx, gy) && g_props) prop_draw(scr, px, py, PR_SACK);
            else if (cn_ground_at(net, gx, gy)) {      /* sacco a terra */
                gfx_fill_rect(scr, px + P(2), py + P(22), P(8), P(8), 0x8B5A2B);
                gfx_fill_rect(scr, px + P(4), py + P(20), P(4), P(2), 0xC08040);
            }
            if (cn_plant_at(net, gx, gy, sp, sizeof sp, &st) != 0) continue;
            if (g_props) { prop_draw(scr, px, py, PR_PLANT0 + (st >= 0 && st < 3 ? st : 0)); continue; }
            gfx_fill_rect(scr, px + P(11), py + P(11), P(10), P(10), COL[st >= 0 && st < 3 ? st : 0]);
            char ini[2] = { sp[0], 0 };
            gfx_text(scr, px + P(15), py + P(13), ini, 0x000000, g_ui);
        }
}

/* ------------------------------------------------------------------ schermata di accesso e registrazione */
enum { LF_USER, LF_PASS, LF_MAIL, LF_SERVER, LF_GO, LF_SWITCH };
typedef struct {
    int  reg;                    /* 0 accesso, 1 registrazione */
    int  sel;
    int  local;                  /* server integrato: niente campo "server" */
    char user[25], pass[65], mail[81], server[100];
    char msg[128];
    uint32_t msg_col;
} login_form;

static int login_rows(const login_form *f, int *rows)
{
    int n = 0;
    rows[n++] = LF_USER; rows[n++] = LF_PASS;
    if (f->reg) rows[n++] = LF_MAIL;
    if (!f->local) rows[n++] = LF_SERVER;
    rows[n++] = LF_GO; rows[n++] = LF_SWITCH;
    return n;
}

static void login_draw(gfx_image *hud, const login_form *f)
{
    static const char *LBL[4] = { "nome utente", "password", "e-mail", "server" };
    int rows[6], n = login_rows(f, rows);
    int w = 200, h = 54 + n * 16, x = g_hud_w / 2 - w / 2, y = g_hud_h / 2 - h / 2;
    gfx_panel(hud, x, y, w, h);
    const char *ttl = g_font_title ? "Altworld" : "ALTWORLD";
    gfx_text(hud, g_hud_w / 2 - gfx_text_width(ttl, 2) / 2, y + 3, ttl, 0xC09040, 2);
    const char *sub = f->reg ? "nuovo personaggio" : "accesso";
    gfx_text(hud, g_hud_w / 2 - gfx_text_width(sub, 1) / 2, y + 22, sub, 0x908070, 1);
    int ry = y + 32;
    for (int i = 0; i < n; i++, ry += 16) {
        int r = rows[i], on = i == f->sel;
        if (r <= LF_SERVER) {
            char b[112];
            const char *v = r == LF_USER ? f->user : r == LF_MAIL ? f->mail : r == LF_SERVER ? f->server : NULL;
            if (r == LF_PASS) { size_t k = strlen(f->pass); memset(b, '*', k); b[k] = 0; }
            else snprintf(b, sizeof b, "%s", v);
            if (on) strcat(b, "_");
            gfx_text(hud, x + 8, ry, LBL[r], on ? 0xFFE080 : 0x908070, 1);
            gfx_fill_rect(hud, x + 70, ry - 2, w - 78, 9, on ? 0x302818 : 0x201C18);
            /* le voci lunghe mostrano la parte finale */
            const char *show = b;
            while (gfx_text_width(show, 1) > w - 82) show++;
            gfx_text(hud, x + 72, ry, show, 0xFFFFFF, 1);
        } else {
            const char *t = r == LF_GO ? (f->reg ? "[ crea il personaggio ]" : "[ entra ]")
                                       : (f->reg ? "ho gia' un account: accedi" : "nuovo giocatore? registrati");
            if (on) gfx_fill_rect(hud, x + 6, ry - 2, w - 12, 9, 0x403020);
            gfx_text(hud, g_hud_w / 2 - gfx_text_width(t, 1) / 2, ry, t, on ? 0xFFE080 : 0xB0A090, 1);
        }
    }
    if (f->msg[0]) {
        int mw = gfx_text_width(f->msg, 1);
        gfx_fill_rect(hud, g_hud_w / 2 - mw / 2 - 3, y + h + 4, mw + 6, 9, 0x101010);
        gfx_text(hud, g_hud_w / 2 - mw / 2, y + h + 6, f->msg, f->msg_col, 1);
    }
    const char *help = "su/giu' o tab: campo   invio: conferma   esc: esci";
    gfx_text(hud, g_hud_w / 2 - gfx_text_width(help, 1) / 2, g_hud_h - 10, help, 0x807060, 1);
}

/* Prova l'accesso (o registrazione + accesso). Ritorna la connessione o NULL con il motivo in f->msg. */
static cnet *login_submit(login_form *f, const char *host_, int port, const char *keyfile)
{
    char err[256], host[128];
    snprintf(host, sizeof host, "%s", host_);
    if (!f->local && parse_address(f->server, host, sizeof host, &port) != 0) {
        snprintf(f->msg, sizeof f->msg, "server: scrivi host:porta (es. %s)", DEFAULT_SERVER);
        return NULL;
    }
    if (!auth_valid_username(f->user)) { snprintf(f->msg, sizeof f->msg, "nome: 3-24 lettere, cifre o _"); return NULL; }
    if (!auth_valid_password(f->pass)) { snprintf(f->msg, sizeof f->msg, "password: 8-64 caratteri, senza spazi"); return NULL; }
    if (f->reg && !auth_valid_email(f->mail)) { snprintf(f->msg, sizeof f->msg, "e-mail non valida"); return NULL; }
    cnet *net = cn_open(host, port, err, sizeof err);
    if (!net) { snprintf(f->msg, sizeof f->msg, "server non raggiungibile (%.90s:%d)", host, port); return NULL; }
    if (f->reg) {
        char key[AUTH_KEY_HEX];
        if (auth_machine_key(keyfile, key) != 0) { snprintf(f->msg, sizeof f->msg, "chiave macchina non creata"); cn_close(net); return NULL; }
        if (cn_register(net, f->user, f->pass, f->mail, key, err, sizeof err) != 0) {
            snprintf(f->msg, sizeof f->msg, "%.120s", err); cn_close(net); return NULL;
        }
    }
    if (cn_login(net, f->user, f->pass, err, sizeof err) != 0) {
        snprintf(f->msg, sizeof f->msg, "%.120s", err); cn_close(net); return NULL;
    }
    return net;
}

static void darken(gfx_image *img)
{
    for (int i = 0; i < img->w * img->h; i++) {
        uint32_t c = img->px[i];
        img->px[i] = 0xFF000000u | (((c >> 1) & 0x7F7F7F) - ((c >> 3) & 0x1F1F1F));   /* 3/8 della luce */
    }
}

/* Ciclo della schermata: ritorna la connessione dopo l'accesso, NULL se la finestra viene chiusa. */
static cnet *login_screen(plat_window *win, gfx_image *scr, gfx_image *hud, altworld *world, const char *host, int port,
                          int local, config *ccfg, const char *cli_cfg, const char *keyfile, long max_frames, const char *shot)
{
    login_form f;
    memset(&f, 0, sizeof f);
    f.local = local;
    snprintf(f.server, sizeof f.server, "%s:%d", host, port);
    snprintf(f.user, sizeof f.user, "%s", cfg_get(ccfg, "login.user", ""));
    f.reg = f.user[0] == 0;                       /* prima volta su questa installazione: registrazione */
    f.sel = f.user[0] ? LF_PASS : LF_USER;
    f.msg_col = 0xFF7060;
    int cam_x = 0, cam_y = 0, t = 0;
    for (;;) {
        plat_event ev;
        int rows[6], n = login_rows(&f, rows), cur = 0;
        for (int i = 0; i < n; i++) if (i == f.sel) cur = rows[i];
        while (plat_window_poll(win, &ev)) {
            if (ev.type == PLAT_EV_CLOSE) return NULL;
            n = login_rows(&f, rows);
            cur = rows[f.sel < n ? f.sel : n - 1];
            if (ev.type == PLAT_EV_CHAR && cur <= LF_SERVER) {
                int ch = ev.key;
                char *b = cur == LF_USER ? f.user : cur == LF_PASS ? f.pass : cur == LF_MAIL ? f.mail : f.server;
                size_t cap = cur == LF_USER ? sizeof f.user : cur == LF_PASS ? sizeof f.pass : cur == LF_MAIL ? sizeof f.mail
                                                                                                             : sizeof f.server;
                int ok = cur == LF_USER ? ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
                                        : (ch > 32 && ch < 127);
                size_t l = strlen(b);
                if (ok && l + 1 < cap) { b[l] = (char)ch; b[l + 1] = 0; }
                continue;
            }
            if (ev.type != PLAT_EV_KEY_DOWN) continue;
            if (ev.key == PLAT_KEY_ESC) return NULL;
            if (ev.key == PLAT_KEY_BACKSPACE && cur <= LF_SERVER) {
                char *b = cur == LF_USER ? f.user : cur == LF_PASS ? f.pass : cur == LF_MAIL ? f.mail : f.server;
                size_t l = strlen(b);
                if (l) b[l - 1] = 0;
            } else if (ev.key == PLAT_KEY_UP) f.sel = (f.sel + n - 1) % n;
            else if (ev.key == PLAT_KEY_DOWN || ev.key == PLAT_KEY_TAB) f.sel = (f.sel + 1) % n;
            else if (ev.key == PLAT_KEY_RETURN) {
                if (cur == LF_SWITCH) { f.reg = !f.reg; f.sel = 0; f.msg[0] = 0; }
                else if (cur == LF_GO || (cur == LF_PASS && !f.reg) || cur == LF_MAIL || cur == LF_SERVER) {
                    snprintf(f.msg, sizeof f.msg, "connessione...");
                    f.msg_col = 0xC0C0C0;
                    cnet *net = login_submit(&f, host, port, keyfile);
                    f.msg_col = 0xFF7060;
                    if (net) {
                        cfg_set(ccfg, "login.user", f.user);       /* il nome resta proposto la prossima volta */
                        if (!f.local) cfg_set(ccfg, "server.address", f.server);   /* e anche il server */
                        cfg_save(ccfg, cli_cfg);
                        return net;
                    }
                } else f.sel = (f.sel + 1) % n;
            }
        }
        /* sfondo: il villaggio che scorre lentamente, scurito */
        t++;
        cam_x = (g_spawn_x - 12) * g_tile + (t / 2) % (12 * g_tile);
        cam_y = (g_spawn_y - 8) * g_tile;
        gfx_clear(scr, 0);
        render_world(scr, world, cam_x, cam_y, NULL, 0, g_tile, 2 * g_tile);
        apply_lighting(scr, world, cam_x, cam_y, 20, LWX_CLEAR, 0, -1, -1, plat_time_ms());   /* sera: luci accese */
        darken(scr);
        gfx_clear_transparent(hud);
        g_nuiq = g_nuif = g_niconq = 0;
        login_draw(hud, &f);
        gfx_blit_scaled(scr, 0, 0, hud, g_ui);
        ui_flush(scr);
        plat_window_present(win, scr->px);
        if (max_frames >= 0 && t >= max_frames) {          /* prove: screenshot della schermata e uscita */
            if (shot) gfx_save_bmp(scr, shot);
            return NULL;
        }
        plat_sleep_ms(16);
    }
}

/* ------------------------------------------------------------------ animazione lato client
 * Il server manda solo il riquadro (POS); il client fa scorrere lo sprite verso il nuovo riquadro e anima il
 * passo con il ciclo classico 1-0-2-0 (passo, fermo, altro passo, fermo) in base alla strada percorsa.
 * Un'azione d'attacco fa un breve slancio verso la direzione guardata. */
#define ANIM_MAX 256
typedef struct { int id, used; double vx, vy, walked; int moving; uint64_t lunge_until, seen, work_until; int work_kind, work_dir; } anim_state;
static anim_state g_anim[ANIM_MAX];

static anim_state *anim_get(int id)
{
    anim_state *free_slot = NULL;
    for (int i = 0; i < ANIM_MAX; i++) {
        if (g_anim[i].used && g_anim[i].id == id) return &g_anim[i];
        if (!g_anim[i].used && !free_slot) free_slot = &g_anim[i];
    }
    if (!free_slot) {                                  /* tabella piena: si ricicla il piu' vecchio */
        free_slot = &g_anim[0];
        for (int i = 1; i < ANIM_MAX; i++) if (g_anim[i].seen < free_slot->seen) free_slot = &g_anim[i];
    }
    memset(free_slot, 0, sizeof *free_slot);
    free_slot->id = id;
    free_slot->vx = free_slot->vy = -1e9;              /* prima apparizione: nessuno scorrimento */
    return free_slot;
}

#define LUNGE_MS 280
#define WORK_MS 520
/* Frame per direzione dalla larghezza del foglio (personaggi: 3 di passo + 2 d'attacco). */
static sprite_sheet *sheet_frames(sprite_sheet *s)
{
    if (s && s->fw > 0 && s->img->w / s->fw > s->frames) s->frames = s->img->w / s->fw;
    return s;
}

/* Aggiorna lo stato visivo verso il riquadro (gx, gy) e compila posizione e frame dell'attore. */
static int g_speed_id = -1;            /* il proprio personaggio va alla velocita' della sua agilita' */
static double g_speed_mult = 1.0;

static void anim_apply(actor *a, int id, int gx, int gy, double dt_ms, uint64_t now)
{
    anim_state *st = anim_get(id);
    st->used = 1;
    st->seen = now;
    double tx = gx * g_tile, ty = gy * g_tile;
    double dx = tx - st->vx, dy = ty - st->vy;
    if (dx * dx + dy * dy > 4.0 * g_tile * g_tile) { st->vx = tx; st->vy = ty; dx = dy = 0; }   /* teletrasporto */
    double dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    /* un riquadro ogni ~160 ms (passo del server); se resta indietro accelera */
    double speed = g_tile / 160.0 * (dist > g_tile ? 2.0 : 1.0) * (id == g_speed_id ? g_speed_mult : 1.0);
    double stepd = speed * dt_ms;
    st->moving = dist > 0.5;
    if (st->moving) {
        if (stepd >= dist) { st->vx = tx; st->vy = ty; st->walked += dist; }
        else {
            /* prima l'asse con piu' strada: i passi sono sulla griglia, in quattro direzioni */
            double mx = dx, my = dy;
            if ((mx < 0 ? -mx : mx) >= (my < 0 ? -my : my)) { mx = mx > 0 ? stepd : -stepd; my = 0; }
            else { my = my > 0 ? stepd : -stepd; mx = 0; }
            st->vx += mx; st->vy += my; st->walked += stepd;
        }
    }
    static const int CYCLE[4] = { 1, 11, 2, 12 };   /* appoggio, gamba che passa, appoggio, l'altra gamba */
    int phase = (int)(st->walked / (g_tile / 2.0)) & 3;
    a->frame = st->moving || CYCLE[phase] != 0 ? CYCLE[phase] : 0;
    if (!st->moving) { a->frame = 0; st->walked = 0; }
    a->has_pix = 1;
    a->pix_x = (int)st->vx;
    a->pix_y = (int)st->vy;
    if (now < st->lunge_until) {                        /* slancio d'attacco: avanti e indietro */
        static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
        double k = (double)(st->lunge_until - now) / (double)LUNGE_MS;   /* 1 -> 0 */
        int off = (int)(g_tile / 6.0 * (k > 0.5 ? (1 - k) * 2 : k * 2));
        a->pix_x += DX[a->dir] * off;
        a->pix_y += DY[a->dir] * off;
        a->frame = k > 0.55 ? 3 : 4;                    /* carica e fendente (fogli a 5 frame; gli altri: passo) */
    } else if (now < st->work_until) {                  /* lavoro: taglio 5-6, scavo 7-8, a mano 9-10 */
        double k = (double)(st->work_until - now) / (double)WORK_MS;
        int base = 5 + 2 * (st->work_kind < 0 ? 0 : st->work_kind > 2 ? 2 : st->work_kind);
        a->frame = base + (st->work_kind == 2 ? (int)(k * 4) % 2 : k > 0.5 ? 0 : 1);
        a->dir = st->work_dir;
    }
}

static void anim_lunge(int id, uint64_t now) { anim_get(id)->lunge_until = now + LUNGE_MS; }
static void anim_work(int id, int kind, int dir, uint64_t now)
{
    anim_state *st = anim_get(id);
    st->work_until = now + WORK_MS; st->work_kind = kind; st->work_dir = dir;
}

#define RUN_MULT 1.6   /* corsa: deve coincidere con run_speed_pct del server (160) */
#define MOVE_MS 165   /* intervallo tra due MOVE tenendo premuto: un passo del server (150 ms) con margine */

/* Riquadro su cui agira' l'azione: angoli tratteggiati davanti al personaggio. */
static void draw_target(gfx_image *scr, int px, int py)
{
    int t = g_tile, k = t / 5;
    for (int i = 0; i < k; i++) {
        uint32_t c = (i & 1) ? 0xE0C060 : 0x806020;
        int pts[8][2] = { { px + i, py }, { px, py + i }, { px + t - 1 - i, py }, { px + t - 1, py + i },
                          { px + i, py + t - 1 }, { px, py + t - 1 - i }, { px + t - 1 - i, py + t - 1 },
                          { px + t - 1, py + t - 1 - i } };
        for (int j = 0; j < 8; j++) gfx_fill_rect(scr, pts[j][0], pts[j][1], 1, 1, c);
    }
}

int main(int argc, char **argv)
{
    const char *connect_to = NULL, *name = NULL, *assets = "data", *shot = NULL, *start_ui = NULL;
    int start_sel = 0;   /* prove: riga preselezionata del pannello */
    const char *keyfile = "config/machine.key";
    const char *srv_cfg = "config/server.cfg", *cli_cfg = "config/altworld.cfg";
    int host_mode = 0, scale = -1;
    long max_frames = -1, send_at = -1;
    if (plat_chdir_app_root(argv[0], "data/maps") != 0)
        fprintf(stderr, "cartella data/maps non trovata: avvia il client dalla cartella del progetto\n");
    const char *send_cmd = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--connect") && i + 1 < argc) connect_to = argv[++i];
        else if (!strcmp(argv[i], "--name") && i + 1 < argc) name = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--assets") && i + 1 < argc) assets = argv[++i];
        else if (!strcmp(argv[i], "--config") && i + 1 < argc) cli_cfg = argv[++i];
        else if (!strcmp(argv[i], "--key") && i + 1 < argc) keyfile = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--ui") && i + 1 < argc) start_ui = argv[++i];
        else if (!strcmp(argv[i], "--hour") && i + 1 < argc) g_force_hour = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sel") && i + 1 < argc) start_sel = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--open") && i + 1 < argc) {      /* prove: gruppi aperti, separati da ';' */
            char tmp[256];
            snprintf(tmp, sizeof tmp, "%s", argv[++i]);
            for (char *t = strtok(tmp, ";"); t; t = strtok(NULL, ";")) { tree_toggle(&g_work_tree, t); tree_toggle(&g_bag_tree, t); }
        }
        else if (!strcmp(argv[i], "--weather") && i + 1 < argc) g_force_wx = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--send") && i + 1 < argc) send_cmd = argv[++i];   /* prove: comando prima della foto */
        else if (!strcmp(argv[i], "--send-at") && i + 1 < argc) send_at = atol(argv[++i]);
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--host")) { host_mode = 1; if (i + 1 < argc && argv[i + 1][0] != '-') srv_cfg = argv[++i]; }
    }
    char err[256], host[128] = "localhost";
    int port = 2912;
    server *srv = NULL;
    plat_thread *th = NULL;
    if (host_mode) {
        config cfg = { .n = 0 };
        server_config sc;
        server_config_defaults(&sc);
        cfg_load(&cfg, srv_cfg);
        server_config_from(&sc, &cfg);
        srv = server_create(&sc, err, sizeof err);
        if (!srv) { fprintf(stderr, "server integrato: %s\n", err); return 1; }
        port = server_port(srv);
        th = plat_thread_create(server_thread, srv);
    }

    /* tasti: un file unico per installazione, rebind per azione */
    config ccfg = { .n = 0 };
    input_map keys;
    input_defaults(&keys);
    if (cfg_load(&ccfg, cli_cfg) == 0) input_load(&keys, &ccfg);
    belt_load(&ccfg);
    if (!host_mode) {          /* server: --connect, altrimenti quello scelto nelle opzioni (server.address) */
        const char *addr = connect_to ? connect_to : cfg_get(&ccfg, "server.address", DEFAULT_SERVER);
        if (parse_address(addr, host, sizeof host, &port) != 0) {
            fprintf(stderr, "indirizzo del server non valido: %s (uso host:porta)\n", addr);
            parse_address(DEFAULT_SERVER, host, sizeof host, &port);
        }
    }

    char path[300];
    snprintf(path, sizeof path, "%s/maps", assets);
    /* dimensioni del mondo in mappe dal file generato con le mappe (predefinite 2x1) */
    config wcfg = { .n = 0 };
    char wpath[320];
    snprintf(wpath, sizeof wpath, "%s/world.cfg", path);
    cfg_load(&wcfg, wpath);
    g_spawn_x = cfg_get_int(&wcfg, "spawn_x", 10);
    g_spawn_y = cfg_get_int(&wcfg, "spawn_y", 12);
    g_indoor_my = cfg_get_int(&wcfg, "indoor_my", -1);
    altworld *world = world_open(path, cfg_get_int(&wcfg, "world_w", 2), cfg_get_int(&wcfg, "world_h", 1), 0);
    if (world) {
        g_tile = world->tile;
        g_scr_w = g_tile * 15; g_scr_h = g_tile * 17 / 2;      /* vista larga (960x544 con riquadri da 64) */
        g_ui = g_ui_base = g_tile / 32 > 1 ? g_tile / 32 : 1;
        int rw, rh;                                             /* risoluzione scelta nelle opzioni */
        if (sscanf(cfg_get(&ccfg, "video.resolution", ""), "%dx%d", &rw, &rh) == 2 && rw >= 320 && rh >= 180 &&
            rw <= 3840 && rh <= 2160) {
            g_ui = ui_scale_for(rh);
            g_scr_w = rw - rw % (2 * g_ui); g_scr_h = rh - rh % (2 * g_ui);
        }
        g_hud_w = g_scr_w / g_ui; g_hud_h = g_scr_h / g_ui;
    }
    gfx_image *scr = gfx_create(g_scr_w, g_scr_h), *hud = gfx_create(g_hud_w, g_hud_h);
    snprintf(g_assets_dir, sizeof g_assets_dir, "%s", path);
    ui_fonts_load(path, hud);
    icons_load(path);
    icons_rescale();
    /* ingrandimento intero della finestra: --scale, poi window.scale nel file (0 = adatta allo schermo) */
    if (scale < 0) scale = cfg_get_int(&ccfg, "window.scale", 0);
    plat_window *win = plat_window_open_scaled(g_scr_w, g_scr_h, scale, "altworld");
    if (!world || !scr || !hud || !win) { fprintf(stderr, "grafica non disponibile\n"); return 1; }

    /* --name: accesso automatico di prova (password derivata dal nome); senza: schermata di accesso */
    cnet *net = name ? cn_connect(host, port, name, err, sizeof err)
                     : login_screen(win, scr, hud, world, host, port, host_mode, &ccfg, cli_cfg, keyfile,
                                                    max_frames, shot);
    if (!net) {
        if (name) fprintf(stderr, "%s\n", err);
        plat_window_close(win);
        if (srv) { server_stop(srv); plat_thread_join(th); server_destroy(srv); }
        return name ? 1 : 0;
    }
    if (!name) name = cfg_get(&ccfg, "login.user", "Player");
    cn_set_auto_vote(net, 1);                     /* voto distribuito: il client aggiunge il suo numero a 3 bit */

    /* fogli sprite: 1 riquadro di larghezza, 2 di altezza, 3 frame, salvo diversa indicazione nel .meta */
    snprintf(path, sizeof path, "%s/maps/body.bmp", assets);
    sprite_sheet *body = sheet_frames(sprite_load_meta(path, g_tile, g_tile * 2, 3));
    if (!body) { fprintf(stderr, "sprite non disponibile: %s\n", path); cn_close(net); return 1; }
    sprite_sheet *body_mob = sprite_tinted(body, 0xFF6060), *body_npc = sprite_tinted(body, 0x80FF80);
    snprintf(path, sizeof path, "%s/maps/npc.bmp", assets);           /* NPG: foglio dedicato se c'e' */
    sprite_sheet *npc_sheet = sprite_load_meta(path, body->fw, body->fh, 3);
    snprintf(path, sizeof path, "%s/maps/props.bmp", assets);
    g_props = gfx_load_bmp(path);
    if (g_props && (g_props->w < PR_COUNT * g_tile || g_props->h < 2 * g_tile)) { gfx_destroy(g_props); g_props = NULL; }
    /* strati del paperdoll per slot d'equipaggiamento (maschera GEAR): file assente = pezzo non disegnato */
    static const struct { int slot, layer; const char *file; } GEAR_LAYER[] = {
        { EQ_HELM, PD_HELMET, "helmet" }, { EQ_CHEST, PD_CHEST, "chest" }, { EQ_PANTS, PD_PANTS, "pants" },
        { EQ_BOOTS, PD_BOOTS, "boots" }, { EQ_GLOVES, PD_GLOVES, "gloves" },
        { EQ_PAULDRONS, PD_PAULDRONS, "pauldrons" }, { EQ_SHIELD, PD_SHIELD, "shield" },
        { EQ_WEAPON, PD_WEAPON, "weapon" },
    };
    enum { NGEAR = sizeof GEAR_LAYER / sizeof GEAR_LAYER[0] };
    sprite_sheet *gear_sheet[NGEAR];
    for (int i = 0; i < NGEAR; i++) {
        snprintf(path, sizeof path, "%s/maps/%s.bmp", assets, GEAR_LAYER[i].file);
        gear_sheet[i] = sheet_frames(sprite_load_meta(path, body->fw, body->fh, 3));
    }
    /* varianti per materiale, create al primo uso: metallo tinto, cuoio da <pezzo>_leather.bmp */
    static sprite_sheet *gear_var[NGEAR][MAT_COUNT];
    static unsigned char gear_tried[NGEAR][MAT_COUNT];
    /* armi diverse dalla spada: weapon_<tipo>.bmp (assente: foglio della spada), tinte per materiale al primo uso */
    static sprite_sheet *wpn_sheet[IT_COUNT], *wpn_var[IT_COUNT][MAT_COUNT];
    static unsigned char wpn_tried[IT_COUNT][MAT_COUNT];
    for (int k = 0; k < IT_COUNT; k++) {
        if (!item_is_weapon(k) || k == IT_SWORD) continue;
        snprintf(path, sizeof path, "%s/maps/weapon_%s.bmp", assets, item_kind_name((item_kind)k));
        wpn_sheet[k] = sheet_frames(sprite_load_meta(path, body->fw, body->fh, 3));
    }

    int run_held = 0;
    int held[4] = { 0 }, facing = LG_DIR_DOWN, running = 1, ui = UI_GAME, menu_sel = 0, list_sel = 0;
    uint64_t last_frame_ms = 0, next_move_ms = 0;
    int eq_slot = 0;
    int mouse_facing = cfg_get_int(&ccfg, "mouse.facing", 0);
    static char work[WORK_MAX][40], rows[WORK_MAX][40];
    static cn_menu_act acts[ACT_MAX];
    int nbase = cn_work_list(work, WORK_MAX), nwork = nbase, nact = 0, act_back = UI_GAME;
    char act_title[32] = "";                 /* elenco degli ordini aperto da un dialogo: nome di chi parla */
    g_wnet = net;
    cn_request_inventory(net);                          /* la cintura mostra subito cibo e pozioni */
    textbox tb = { 0 };
    keymenu km;
    memset(&km, 0, sizeof km);
    if (start_ui) {                                   /* per screenshot e prove */
        if (!strcmp(start_ui, "main")) ui = UI_MAIN;
        else if (!strcmp(start_ui, "inventory")) { ui = UI_INVENTORY; cn_request_inventory(net); }
        else if (!strcmp(start_ui, "keys")) { ui = UI_KEYS; keymenu_open(&km); }
        else if (!strcmp(start_ui, "res")) ui = UI_RES;
        else if (!strcmp(start_ui, "work")) { ui = UI_WORK; cn_request_inventory(net); }
        else if (!strcmp(start_ui, "equip")) { ui = UI_EQUIP; cn_request_inventory(net); }
        else if (!strcmp(start_ui, "npc")) { ui = UI_NPC; cn_request_npcs(net); }
        else if (!strcmp(start_ui, "name")) { ui = UI_NPC; textbox_open(&tb, "nome del mercenario", "HIRE mercenary"); }
        list_sel = start_sel;
    }
    msglog log = { .n = 0 };
    log_add(&log, "benvenuto nel villaggio");
    log_add(&log, "frecce/wasd: muovi  maiusc: corri  z: azione  esc: menu");
    log_add(&log, "b: borsa  e: equipaggiamento  l: lavora  c: compagni  p: proprieta'");
    log_add(&log, "per entrare in una casa cammina sulla porta");
    long n = 0;
    while (running && (max_frames < 0 || n++ < max_frames)) {
        plat_event ev;
        if (send_cmd && n == (send_at >= 0 ? send_at : max_frames - 12)) { cn_send(net, send_cmd); log_add(&log, send_cmd); }
        while (plat_window_poll(win, &ev)) {
            if (ev.type == PLAT_EV_CLOSE) running = 0;
            if (tb.open) {                                 /* il campo di testo prende tutti i tasti */
                char cmd[256];
                if (textbox_event(&tb, &ev, cmd, sizeof cmd)) {
                    if (!strncmp(cmd, "#SERVER ", 8)) {    /* opzione locale: indirizzo per il prossimo accesso */
                        char h_[100], b_[160];
                        int p_;
                        if (parse_address(cmd + 8, h_, sizeof h_, &p_) != 0) log_add(&log, "! server: scrivi host:porta");
                        else {
                            snprintf(b_, sizeof b_, "%s:%d", h_, p_);
                            cfg_set(&ccfg, "server.address", b_);
                            if (cfg_save(&ccfg, cli_cfg) != 0) log_add(&log, "! configurazione non salvata");
                            snprintf(b_, sizeof b_, "server %s:%d: vale dal prossimo accesso", h_, p_);
                            log_add(&log, b_);
                        }
                        continue;
                    }
                    cn_send(net, cmd);
                    log_add(&log, cmd);
                    cn_request_npcs(net);
                }
                continue;
            }
            if (ui == UI_KEYS) {
                keymenu_event(&km, &keys, &ev);
                if (!km.open) {
                    if (km.saved) {                        /* un file unico per installazione */
                        input_store(&keys, &ccfg);
                        if (cfg_save(&ccfg, cli_cfg) == 0) log_add(&log, "tasti salvati");
                        else log_add(&log, "! configurazione non salvata");
                    }
                    ui = UI_GAME;
                }
                continue;
            }
            /* il puntatore orienta il personaggio solo se richiesto (mouse.facing=1): altrimenti basta sfiorare
             * il mouse per girarsi e l'azione va a vuoto */
            if (ev.type == PLAT_EV_MOUSE_MOVE) { if (ui == UI_GAME && mouse_facing) facing = dir_from_pointer(ev.x, ev.y); continue; }
            int down = ev.type == PLAT_EV_KEY_DOWN || ev.type == PLAT_EV_MOUSE_DOWN;
            int up = ev.type == PLAT_EV_KEY_UP || ev.type == PLAT_EV_MOUSE_UP;
            if (!down && !up) continue;
            int dev = (ev.type == PLAT_EV_KEY_DOWN || ev.type == PLAT_EV_KEY_UP) ? DEV_KEYBOARD : DEV_MOUSE;
            int act = input_lookup(&keys, (input_device)dev, dev == DEV_KEYBOARD ? ev.key : ev.button);
            int esc = dev == DEV_KEYBOARD && ev.key == PLAT_KEY_ESC;
            if (ui != UI_GAME) {                           /* menu: il mondo continua, il personaggio si ferma */
                if (!down) continue;
                if (esc && ui == UI_EQPICK) { ui = UI_EQUIP; continue; }
                if (esc && ui == UI_ACT) { ui = act_back; list_sel = 0; act_title[0] = 0; continue; }
                if (esc || act == ACT_MENU) { ui = UI_GAME; continue; }
                if (panel_of(act) >= 0) {                  /* scorciatoia: apre il pannello, o lo chiude se e' gia' aperto */
                    ui = ui == panel_of(act) ? UI_GAME : open_panel(act, net);
                    list_sel = eq_slot = 0;
                    continue;
                }
                int ok = act == ACT_ACTION || (dev == DEV_KEYBOARD && ev.key == PLAT_KEY_RETURN);
                if (ui == UI_MAIN) {
                    if (act == ACT_UP) menu_sel = (menu_sel + MAIN_N - 1) % MAIN_N;
                    else if (act == ACT_DOWN) menu_sel = (menu_sel + 1) % MAIN_N;
                    else if (ok) {
                        list_sel = eq_slot = 0;
                        if (menu_sel < 5) ui = open_panel(MAIN_ACT[menu_sel], net);
                        else if (menu_sel == MM_KEYS) { ui = UI_KEYS; keymenu_open(&km); }
                        else if (menu_sel == MM_RES) {
                            ui = UI_RES;
                            for (int i = 0; i < RES_N; i++) if (RES_LIST[i][0] == g_scr_w && RES_LIST[i][1] == g_scr_h) list_sel = i;
                        }
                        else if (menu_sel == MM_SERVER) {
                            textbox_open(&tb, "server (host:porta)", "#SERVER");
                            tb.free_text = 1;
                            snprintf(tb.buf, sizeof tb.buf, "%s", cfg_get(&ccfg, "server.address", DEFAULT_SERVER));
                            tb.len = (int)strlen(tb.buf);
                            ui = UI_GAME;
                        }
                        else if (menu_sel == MM_QUIT) running = 0;
                        else ui = UI_GAME;
                    }
                } else if (ui == UI_RES) {
                    if (act == ACT_UP && list_sel > 0) list_sel--;
                    else if (act == ACT_DOWN && list_sel + 1 < RES_N) list_sel++;
                    else if (ok && list_sel < RES_N) {
                        char b[64];
                        if (apply_resolution(RES_LIST[list_sel][0], RES_LIST[list_sel][1], &scr, &hud, win) == 0) {
                            snprintf(b, sizeof b, "%dx%d", g_scr_w, g_scr_h);
                            cfg_set(&ccfg, "video.resolution", b);
                            snprintf(b, sizeof b, "risoluzione %dx%d", g_scr_w, g_scr_h);
                            log_add(&log, cfg_save(&ccfg, cli_cfg) == 0 ? b : "! configurazione non salvata");
                        }
                    }
                } else if (ui == UI_EQUIP) {
                    if (act == ACT_UP) eq_slot = (eq_slot + EQ_ROWS - 1) % EQ_ROWS;
                    else if (act == ACT_DOWN) eq_slot = (eq_slot + 1) % EQ_ROWS;
                    else if (ok) { ui = UI_EQPICK; list_sel = slot_worn(net, eq_slot) ? 1 : 0; }
                } else if (ui == UI_EQPICK) {
                    int idx[64], ni = slot_items(net, eq_slot, idx, 64);
                    if (act == ACT_UP && list_sel > 0) list_sel--;
                    else if (act == ACT_DOWN && list_sel < ni) list_sel++;
                    else if (ok) {
                        char cmd[32] = "";
                        const cn_item *worn = slot_worn(net, eq_slot);
                        if (list_sel == 0 && worn) snprintf(cmd, sizeof cmd, "UNEQUIP %d", worn->id);
                        else if (list_sel > 0 && !cn_item_at(net, idx[list_sel - 1])->equipped) {
                            if (eq_slot >= EQ_COUNT && worn) {          /* borsa: si toglie quella della riga */
                                snprintf(cmd, sizeof cmd, "UNEQUIP %d", worn->id);
                                cn_send(net, cmd);
                            }
                            snprintf(cmd, sizeof cmd, "EQUIP %d", cn_item_at(net, idx[list_sel - 1])->id);
                        }
                        if (cmd[0]) { cn_send(net, cmd); cn_request_inventory(net); }
                        ui = UI_EQUIP;
                    }
                } else if (ui == UI_NPC || ui == UI_PROPS || ui == UI_ACT) {
                    int total = ui == UI_NPC ? cn_npc_count(net) + 3 : ui == UI_PROPS ? cn_prop_count(net) : nact;
                    if (act == ACT_UP && list_sel > 0) list_sel--;
                    else if (act == ACT_DOWN && list_sel + 1 < total) list_sel++;
                    else if (ok && ui == UI_NPC && list_sel < cn_npc_count(net)) {
                        char c2[ACT_MAX][40], l2[ACT_MAX][32];
                        nact = cn_npc_actions(cn_npc_at(net, list_sel), c2, l2, ACT_MAX);
                        for (int i = 0; i < nact; i++) {
                            memset(&acts[i], 0, sizeof acts[i]);
                            snprintf(acts[i].cmd, sizeof acts[i].cmd, "%s", c2[i]);
                            snprintf(acts[i].label, sizeof acts[i].label, "%s", l2[i]);
                        }
                        act_back = UI_NPC; ui = UI_ACT; list_sel = 0;
                    } else if (ok && ui == UI_NPC && list_sel < total) {
                        textbox_open(&tb, "nome del nuovo NPG", HIRE_CMD[list_sel - cn_npc_count(net)]);
                    } else if (ok && ui == UI_PROPS && list_sel < total) {
                        nact = cn_prop_actions(net, cn_prop_at(net, list_sel), acts, ACT_MAX);
                        act_back = UI_PROPS; ui = UI_ACT; list_sel = 0;
                    } else if (ok && ui == UI_ACT && list_sel < nact) {
                        const cn_menu_act *a = &acts[list_sel];
                        int bi;
                        char bkey[40];
                        if (sscanf(a->cmd, "#BELT %d %39s", &bi, bkey) == 2 && bi >= 0 && bi < BELT_N) {
                            char k[16], lb[80], nm[48];
                            for (int j = 0; j < BELT_N; j++) if (!strcmp(g_belt[j], bkey)) g_belt[j][0] = 0;
                            snprintf(g_belt[bi], sizeof g_belt[bi], "%s", bkey);
                            for (int j = 0; j < BELT_N; j++) {
                                snprintf(k, sizeof k, "belt.%d", j + 1);
                                cfg_set(&ccfg, k, g_belt[j]);
                            }
                            cfg_save(&ccfg, cli_cfg);
                            snprintf(lb, sizeof lb, "cintura %d: %s", bi + 1, item_it(bkey, nm, sizeof nm));
                            log_add(&log, lb);
                        } else if (!strcmp(a->cmd, "#CLOSE")) {
                            /* fine del dialogo */
                        } else if (a->needs_text) textbox_open(&tb, a->prompt, a->cmd);
                        else { cn_send(net, a->cmd); log_add(&log, a->label); }
                        cn_request_inventory(net); cn_request_npcs(net); cn_request_props(net);
                        ui = act_back; list_sel = 0; act_title[0] = 0;
                    }
                } else if (ui == UI_INVENTORY || ui == UI_WORK) {
                    static tree_row TR[TREE_MAX];
                    nwork = work_add_fuse(net, work, nbase, WORK_MAX);
                    int nr = ui == UI_WORK ? work_tree(work, nwork, TR, TREE_MAX) : bag_tree(net, TR, TREE_MAX);
                    int leaf = tree_key(ui == UI_WORK ? &g_work_tree : &g_bag_tree, TR, nr, &list_sel, act, ok);
                    if (leaf >= 0 && ui == UI_WORK && !strcmp(work[leaf], "NOFUSE")) {
                        /* solo spiegazione */
                    } else if (leaf >= 0 && ui == UI_WORK) {
                        char lb[64];
                        cn_send(net, work[leaf]);
                        work_label(work[leaf], lb, sizeof lb);
                        log_add(&log, lb);
                        cn_request_inventory(net);              /* l'inventario cambia: si ricarica */
                    } else if (leaf >= 0) {
                        /* una sola azione semplice: subito; altrimenti il menu degli ordini */
                        nact = cn_item_actions(net, leaf, facing, acts, ACT_MAX);
                        long bq_;
                        const char *ik = leaf < cn_inv_count(net) ? cn_inv_at(net, leaf, &bq_) : NULL;
                        if (ik && consumable_find(ik))            /* ordini locali: posto nella cintura */
                            for (int i = 0; i < BELT_N && nact < ACT_MAX; i++) {
                                memset(&acts[nact], 0, sizeof acts[nact]);
                                snprintf(acts[nact].cmd, sizeof acts[nact].cmd, "#BELT %d %s", i, ik);
                                snprintf(acts[nact].label, sizeof acts[nact].label, "metti nella cintura %d", i + 1);
                                nact++;
                            }
                        if (nact == 1 && !acts[0].needs_text) {
                            cn_send(net, acts[0].cmd);
                            log_add(&log, acts[0].label);
                            cn_request_inventory(net);
                        } else if (nact > 0) { act_back = UI_INVENTORY; ui = UI_ACT; list_sel = 0; }
                    }
                }
                continue;
            }
            if (esc && down) { ui = UI_MAIN; menu_sel = 0; memset(held, 0, sizeof held), run_held = 0; continue; }
            if (down && panel_of(act) >= 0) { ui = open_panel(act, net); list_sel = eq_slot = 0; memset(held, 0, sizeof held), run_held = 0; continue; }
            if (down && act >= ACT_BELT1 && act <= ACT_BELT4) {         /* cintura: usa cibo o pozione */
                const char *bk[BELT_N];
                long bq[BELT_N];
                int i = act - ACT_BELT1;
                belt_items(net, bk, bq);
                if (bk[i]) {
                    char cmd[64], lb[80], nm[48];
                    snprintf(cmd, sizeof cmd, "USE %s", bk[i]);
                    cn_send(net, cmd);
                    snprintf(lb, sizeof lb, "usi: %s", item_it(bk[i], nm, sizeof nm));
                    log_add(&log, lb);
                    cn_request_inventory(net);
                }
                continue;
            }
            if (act == ACT_RUN) { run_held = down; continue; }
            if (act >= ACT_UP && act <= ACT_LEFT) {
                if (down && !held[act]) facing = act;      /* nuova pressione: ci si gira subito */
                held[act] = down;
            }
            else if (act == ACT_ACTION && down) {
                if (dev == DEV_MOUSE) facing = dir_from_pointer(ev.x, ev.y);   /* click: verso il puntatore */
                cn_action(net, facing);
                anim_lunge(cn_self(net), plat_time_ms());
                /* azione su un sacco a terra: raccolta */
                const cn_actor *m = cn_actor_by_id(net, cn_self(net));
                static const int DX[4] = { 0, 0, 1, -1 }, DY[4] = { -1, 1, 0, 0 };
                if (m && (cn_ground_at(net, m->gx + DX[facing], m->gy + DY[facing]) || cn_ground_at(net, m->gx, m->gy))) {
                    char b[24];
                    snprintf(b, sizeof b, "PICKUP %d", facing);
                    cn_send(net, b);
                }
            }
            else if (act == ACT_MENU && down) { ui = UI_MAIN; menu_sel = 0; memset(held, 0, sizeof held), run_held = 0; }
        }
        /* un comando MOVE per passo: un tocco breve = un riquadro esatto, tenendo premuto si cammina al ritmo
         * del server (move_ticks x tick_ms). Prima il client ne mandava uno a ogni fotogramma e il passo in
         * coda faceva superare il punto voluto. */
        for (int d = 0; d < 4 && ui == UI_GAME; d++)
            if (held[d]) {
                uint64_t t = plat_time_ms();
                facing = d;
                if (t >= next_move_ms) {
                    int st_[5]; long steps_;
                    derived_stats dd;
                    if (cn_stats(net, &st_[0], &st_[1], &st_[2], &st_[3], &st_[4], &steps_) == 0) {
                        stats_derive(&(stats){ st_[0], st_[1], st_[2], st_[3], st_[4] }, 100.0, &dd);
                        g_speed_mult = 1.0 + dd.move_speed_pct / 100.0;
                    }
                    double sta_, stamax_;
                    int run = run_held && cn_stamina(net, &sta_, &stamax_) == 0 && sta_ >= 2.0;   /* stamina_run del server */
                    if (run) g_speed_mult *= RUN_MULT;               /* corsa: il server fa lo stesso conto */
                    g_speed_id = cn_self(net);
                    cn_move_run(net, d, run);
                    next_move_ms = t + (uint64_t)(MOVE_MS / g_speed_mult);
                }
                break;
            }

        if (cn_pump(net, 10) < 0) { fprintf(stderr, "disconnesso dal server\n"); break; }
        char evb[128];
        while (cn_pop_event(net, evb, sizeof evb)) {
            const char *t = ev_italian(evb);
            log_add(&log, t ? t : evb);
        }
        {                                                   /* dialogo con un NPG del paese: elenco delle proposte */
            char who[24], text[160], tc[CN_TALK_MAX][48], tl[CN_TALK_MAX][32];
            int nt = cn_talk_take(net, who, sizeof who, text, sizeof text, tc, tl, CN_TALK_MAX);
            if (nt >= 0) {
                char lb[200];
                snprintf(lb, sizeof lb, "%s: %s", who, text);
                log_add(&log, lb);
                if (nt > 0 && !tb.open) {
                    nact = nt < CN_TALK_MAX ? nt : CN_TALK_MAX;
                    for (int i = 0; i < nact; i++) {
                        memset(&acts[i], 0, sizeof acts[i]);
                        snprintf(acts[i].cmd, sizeof acts[i].cmd, "%.47s", tc[i]);
                        snprintf(acts[i].label, sizeof acts[i].label, "%.31s", tl[i]);
                    }
                    snprintf(act_title, sizeof act_title, "%c%s", who[0] >= 'a' && who[0] <= 'z' ? who[0] - 32 : who[0], who + 1);
                    act_back = UI_GAME; ui = UI_ACT; list_sel = 0;
                }
            }
        }
        if (cn_last_error(net)[0]) {
            snprintf(evb, sizeof evb, "! %s", cn_last_error(net));
            log_add(&log, evb);
            cn_clear_reply(net);
        }

        const cn_actor *me = cn_actor_by_id(net, cn_self(net));
        if (me) {
            world_stream(world, me->gx / MAP_W, me->gy / MAP_H);
            actor view[CN_MAX_ACTORS];
            const actor *list[CN_MAX_ACTORS];
            const cn_actor *src[CN_MAX_ACTORS];
            int cnt = 0;
            uint64_t now = plat_time_ms();
            double dt = last_frame_ms ? (double)(now - last_frame_ms) : 16.0;
            if (dt > 200) dt = 200;
            last_frame_ms = now;
            for (int sid, sdir; cn_swing_pop(net, &sid, &sdir);)          /* colpi degli altri e dei mob */
                if (sid != cn_self(net)) anim_lunge(sid, now);
            for (int wid, wk, wd; cn_work_pop(net, &wid, &wk, &wd);)     /* lavori: anche il proprio */
                anim_work(wid, wk, wid == cn_self(net) ? facing : wd, now);
            for (int i = 0; i < CN_MAX_ACTORS; i++) {
                const cn_actor *a = cn_actor_at(net, i);
                if (!a) continue;
                actor_init(&view[cnt], a->gx, a->gy, g_tile);
                view[cnt].dir = a->id == cn_self(net) ? facing : a->dir;
                anim_apply(&view[cnt], a->id, a->gx, a->gy, dt, now);
                view[cnt].doll.layer[PD_BODY] = !strncmp(a->name, "mob_", 4) ? mob_sheet(assets, a->name + 4, body_mob) :
                                                !strncmp(a->name, "npc_", 4) ? folk_sheet(assets, a->name, npc_sheet ? npc_sheet : body_npc) : body;
                for (int g = 0; g < NGEAR; g++) {
                    if (!(a->gear & (1 << GEAR_LAYER[g].slot))) continue;
                    int sl = GEAR_LAYER[g].slot, m = sl < 8 ? a->gear_mat[sl] - 1 : -1;
                    const sprite_sheet *sh = gear_sheet[g];
                    if (m >= 0 && m < MAT_COUNT && gear_sheet[g]) {
                        if (!gear_tried[g][m]) {
                            gear_tried[g][m] = 1;
                            if (m == MAT_LEATHER) {
                                snprintf(path, sizeof path, "%s/maps/%s_leather.bmp", assets, GEAR_LAYER[g].file);
                                gear_var[g][m] = sheet_frames(sprite_load_meta(path, body->fw, body->fh, 3));   /* assente: NULL, aspetto predefinito */
                            } else gear_var[g][m] = metal_tinted(gear_sheet[g], MAT_RAMP[m]);
                        }
                        if (gear_var[g][m]) sh = gear_var[g][m];
                    }
                    /* nelle pose di lavoro (5-10) l'attrezzo e' nel foglio della spada */
                    int wk = a->weapon - 1;
                    if (sl == EQ_WEAPON && wk >= 0 && wk < IT_COUNT && wpn_sheet[wk] && (view[cnt].frame < 5 || view[cnt].frame > 10)) {
                        sh = wpn_sheet[wk];
                        if (m >= 0 && m < MAT_COUNT) {
                            if (!wpn_tried[wk][m]) { wpn_tried[wk][m] = 1; wpn_var[wk][m] = metal_tinted(wpn_sheet[wk], MAT_RAMP[m]); }
                            if (wpn_var[wk][m]) sh = wpn_var[wk][m];
                        }
                    }
                    view[cnt].doll.layer[GEAR_LAYER[g].layer] = sh;
                }
                /* lancia: affondo (13-14) al posto del fendente */
                if (a->weapon - 1 == IT_SPEAR && (view[cnt].frame == 3 || view[cnt].frame == 4) && body->frames >= 15)
                    view[cnt].frame += 10;
                /* passo intermedio (fotogrammi 11-12): solo con i fogli che li hanno, altrimenti la posa da fermo */
                if (view[cnt].frame >= 11 && (!view[cnt].doll.layer[PD_BODY] || view[cnt].doll.layer[PD_BODY]->frames < 13))
                    view[cnt].frame = 0;
                /* pose di lavoro: l'attrezzo sta nello strato dell'arma, che si disegna anche senza arma */
                if (view[cnt].frame >= 5 && view[cnt].frame <= 10 && strncmp(a->name, "mob_", 4) &&
                    !view[cnt].doll.layer[PD_WEAPON])
                    for (int g = 0; g < NGEAR; g++)
                        if (GEAR_LAYER[g].layer == PD_WEAPON) view[cnt].doll.layer[PD_WEAPON] = gear_sheet[g];
                list[cnt] = &view[cnt];
                src[cnt] = a;
                cnt++;
            }
            int self_px = me->gx * g_tile, self_py = me->gy * g_tile;      /* la camera segue lo sprite interpolato */
            for (int i = 0; i < cnt; i++) if (src[i]->id == cn_self(net)) { self_px = view[i].pix_x; self_py = view[i].pix_y; }
            int cam_x = self_px + g_tile / 2 - g_scr_w / 2, cam_y = self_py + g_tile / 2 - g_scr_h / 2;
            gfx_clear(scr, 0);
            render_world(scr, world, cam_x, cam_y, list, cnt, body->fw, body->fh);
            draw_plants(scr, net, cam_x, cam_y);
            if (ui == UI_GAME) {
                static const int TDX[4] = { 0, 0, 1, -1 }, TDY[4] = { -1, 1, 0, 0 };
                draw_target(scr, self_px + TDX[facing] * g_tile - cam_x, self_py + TDY[facing] * g_tile - cam_y);
            }
            {
                int hour = 12, season = 0, wx = 0;
                if (cn_clock(net, &hour, &season, &wx) != 0) { hour = 12; wx = 0; }
                if (g_force_hour >= 0) hour = g_force_hour;
                if (g_force_wx >= 0) wx = g_force_wx;
                int indoor = g_indoor_my >= 0 && me->gy >= g_indoor_my * MAP_H;
                apply_lighting(scr, world, cam_x, cam_y, hour, wx, indoor, self_px, self_py, now);
            }
            gfx_clear_transparent(hud);
            g_nuiq = g_nuif = g_niconq = 0;
            for (int i = 0; i < cnt; i++) {
                const cn_actor *a = src[i];
                const char *nm = a->name[0] ? a->name : name;
                uint32_t col = a->id == cn_self(net) ? 0xFFFF60 : !strcmp(nm, "mob_coniglio") ? 0xD8C8A0 :   /* preda */
                               !strncmp(nm, "mob_", 4) ? 0xFF8080 :
                               !strcmp(nm, "npc_locandiere") || !strcmp(nm, "npc_cameriera") ? 0xE8C890 :   /* paese */
                               !strncmp(nm, "npc_", 4) ? 0x80FF80 : 0xFFFFFF;
                int low = !strcmp(nm, "mob_coniglio") ? body->fh * 5 / 8 : 0;   /* mob piccoli: nome piu' in basso */
                if (!strncmp(nm, "mob_", 4) || !strncmp(nm, "npc_", 4)) nm += 4;
                label(hud, (view[i].pix_x - cam_x + g_tile / 2) / g_ui,
                      (view[i].pix_y - cam_y + g_tile - body->fh + low) / g_ui + 1, nm, col);
                if (a->id == cn_self(net) && cn_resting(net))           /* a letto */
                    label(hud, (view[i].pix_x - cam_x + g_tile / 2) / g_ui + (int)((now / 300) % 3) * 3,
                          (view[i].pix_y - cam_y + g_tile - body->fh) / g_ui - 9 - (int)((now / 300) % 3) * 2,
                          (now / 300) % 3 == 0 ? "z" : (now / 300) % 3 == 1 ? "z z" : "z z z", 0xC8D8FF);
                if (a->help && a->id != cn_self(net) && (now / 400) % 2)   /* inabile: chiede soccorso, lampeggia */
                    label(hud, (view[i].pix_x - cam_x + g_tile / 2) / g_ui,
                          (view[i].pix_y - cam_y + g_tile - body->fh) / g_ui - 9, "SOCCORSO", 0xFF5050);
            }
            for (char nb[80]; cn_notice_pop(net, nb, sizeof nb);) log_add(&log, nb);
            g_menu_open = ui != UI_GAME;
            draw_hud(hud, net, &log);
            if (ui == UI_MAIN) draw_main_menu(hud, menu_sel, &keys);
            else if (ui == UI_RES) draw_res_menu(hud, list_sel);
            else if (ui == UI_EQUIP || ui == UI_EQPICK) draw_equip(hud, net, eq_slot, ui == UI_EQPICK, list_sel);
            else if (ui == UI_INVENTORY) draw_inventory(hud, net, list_sel, facing);
            else if (ui == UI_WORK) { nwork = work_add_fuse(net, work, nbase, WORK_MAX); draw_work(hud, net, work, nwork, list_sel); }
            else if (ui == UI_NPC) draw_list(hud, "Compagni", rows, npc_rows(net, rows, WORK_MAX), list_sel);
            else if (ui == UI_PROPS) draw_list(hud, "Proprieta'", rows, prop_rows(net, rows, WORK_MAX), list_sel);
            else if (ui == UI_ACT) {
                for (int i = 0; i < nact; i++) snprintf(rows[i], 40, "%.31s", acts[i].label);
                draw_list(hud, act_title[0] ? act_title : "Ordini", rows, nact, list_sel);
            }
            if (tb.open) draw_textbox(hud, &tb);
            else if (ui == UI_KEYS) keymenu_draw(&km, &keys, hud);
            gfx_blit_scaled(scr, 0, 0, hud, g_ui);
            draw_flasks(scr, net, now);
            ui_flush(scr);
            plat_window_present(win, scr->px);
        }
        plat_sleep_ms(16);
    }
    if (shot && gfx_save_bmp(scr, shot) != 0) fprintf(stderr, "screenshot non salvato: %s\n", shot);
    for (int i = 0; i < MOB_SHEETS; i++) sprite_free(g_mob_sheet[i].s);
    sprite_free(npc_sheet);
    if (g_props) gfx_destroy(g_props);
    for (int i = 0; i < NGEAR; i++) {
        sprite_free(gear_sheet[i]);
        for (int m = 0; m < MAT_COUNT; m++) if (gear_var[i][m]) sprite_free(gear_var[i][m]);
    }
    sprite_free(body_mob);
    sprite_free(body_npc);
    sprite_free(body);
    plat_window_close(win);
    gfx_destroy(hud);
    gfx_destroy(scr);
    world_close(world);
    cn_close(net);
    if (srv) { server_stop(srv); plat_thread_join(th); server_destroy(srv); }
    return 0;
}
