/* alteditor.c - editor mappe (X11), stesse API grafiche del gioco.
 *   alteditor [<dir-mondo> <mx> <my>] [--world WxH] [--tileset file.bmp]   (senza: data/maps 0 0)
 * Se la mappa non esiste viene creata come estensione, copiando i bordi dei vicini.
 * Mouse: sx disegna, dx cancella, click nella palette (destra) sceglie il tile.
 * Tasti: 0-5 livello, frecce scorrono, S salva mappa e file eventi (map_X_Y.ev), Esc esce.
 * Modalita': T tile, B blocchi, G giardini, R risorse (R di nuovo cambia albero/quercia/roccia),
 * P porte della proprieta' (+/- cambia il numero), Z zone consacrate (due click sinistri = angoli opposti del
 * rettangolo; il destro toglie la zona sotto il puntatore). In modalita' eventi il tasto destro svuota il riquadro.
 * Trigger, oggetti e respawn si scrivono nel file .ev; mapsql lo converte in SQL per il server. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/render.h"
#include "../engine/mapedit.h"
#include "../engine/font.h"
#include "../logic/evfile.h"
#include "../common/config.h"

#define SCR_W 800
#define SCR_H 600
#define PAL_W 160
static int g_t = 32;          /* lato del riquadro: dalle mappe esistenti, --tile per un mondo nuovo */

enum { MODE_TILE = 0, MODE_BLOCK, MODE_GARDEN, MODE_RESOURCE, MODE_DOOR, MODE_ZONE };
static const char *MODE_NAME[] = { "tile", "blocchi", "giardini", "risorse", "porte", "zone consacrate" };
static const char *RES_KIND[] = { "albero", "quercia", "roccia" };

/* Testo con il carattere del client (font.bmp di scripts/art_font.py, nella cartella del mondo): gfx_text passa
 * di qui; senza atlante resta il carattere a pixel del motore. */
static gfx_font *g_font;
static int ed_text(void *ctx, gfx_image *dst, int x, int y, const char *s, uint32_t rgb, int scale)
{
    (void)ctx; (void)scale;
    return g_font ? font_draw(dst, g_font, x, y, s, rgb, 1) : -1;
}
static int ed_width(void *ctx, const char *s, int scale)
{
    (void)ctx; (void)scale;
    return g_font ? font_width(g_font, s) : -1;
}

static void ev_click(evfile *e, int mode, int gx, int gy, int erase, int res_kind, int prop)
{
    if (erase) { ev_clear_cell(e, gx, gy); return; }
    ev_clear_cell(e, gx, gy);                      /* un solo tipo di voce per riquadro */
    if (mode == MODE_BLOCK && e->n_blocks < EV_MAX) e->blocks[e->n_blocks++] = (ev_block){ gx, gy, 255 };
    else if (mode == MODE_GARDEN && e->n_gardens < EV_MAX) e->gardens[e->n_gardens++] = (ev_garden){ gx, gy, 0 };
    else if (mode == MODE_RESOURCE && e->n_resources < EV_MAX) {
        ev_resource *r = &e->resources[e->n_resources++];
        r->gx = gx; r->gy = gy; r->age = 0; r->respawn_s = 300;
        snprintf(r->kind, sizeof r->kind, "%s", RES_KIND[res_kind]);
    } else if (mode == MODE_DOOR && e->n_doors < EV_MAX) {
        e->doors[e->n_doors++] = (ev_door){ gx, gy, prop };
        int have = 0;
        for (int i = 0; i < e->n_props; i++) have |= e->props[i].id == prop;
        if (!have && e->n_props < 64) {                /* proprieta' nuova: il proprietario si sceglie nel file */
            ev_property *p = &e->props[e->n_props++];
            p->id = prop;
            snprintf(p->name, sizeof p->name, "casa%d", prop);
            snprintf(p->owner, sizeof p->owner, "nessuno");
        }
    }
}

/* Segni delle voci del file eventi sopra la mappa. */
static void draw_events(gfx_image *scr, const evfile *e, int ox, int oy, int camx, int camy)
{
#define AT(v) ((v).gx - ox) * g_t - camx, ((v).gy - oy) * g_t - camy
    for (int i = 0; i < e->n_blocks; i++) {
        int x, y; x = (e->blocks[i].gx - ox) * g_t - camx; y = (e->blocks[i].gy - oy) * g_t - camy;
        gfx_fill_rect(scr, x, y, g_t, 3, 0xFF3030); gfx_fill_rect(scr, x, y + g_t - 3, g_t, 3, 0xFF3030);
        gfx_fill_rect(scr, x, y, 3, g_t, 0xFF3030); gfx_fill_rect(scr, x + g_t - 3, y, 3, g_t, 0xFF3030);
    }
    for (int i = 0; i < e->n_gardens; i++) {
        int x = (e->gardens[i].gx - ox) * g_t - camx, y = (e->gardens[i].gy - oy) * g_t - camy;
        gfx_fill_rect(scr, x + 4, y + 26, 24, 3, 0x30FF30);
        gfx_text(scr, x + 12, y + 12, "G", 0x30FF30, 1);
    }
    for (int i = 0; i < e->n_resources; i++) {
        int x = (e->resources[i].gx - ox) * g_t - camx, y = (e->resources[i].gy - oy) * g_t - camy;
        char t[2] = { (char)(e->resources[i].kind[0] - 32), 0 };
        gfx_fill_rect(scr, x + 9, y + 9, 14, 14, 0x202020);
        gfx_text(scr, x + 11, y + 11, t, 0xFFFFFF, 2);
    }
    for (int i = 0; i < e->n_doors; i++) {
        int x = (e->doors[i].gx - ox) * g_t - camx, y = (e->doors[i].gy - oy) * g_t - camy;
        char t[8];
        snprintf(t, sizeof t, "P%d", e->doors[i].prop);
        gfx_fill_rect(scr, x + 4, y + 4, 24, 9, 0x806000);
        gfx_text(scr, x + 6, y + 6, t, 0xFFFF60, 1);
    }
    for (int i = 0; i < e->n_safezones; i++) {          /* contorno azzurro e nome */
        const ev_safezone *z = &e->safezones[i];
        int x = (z->x1 - ox) * g_t - camx, y = (z->y1 - oy) * g_t - camy;
        int w = (z->x2 - z->x1 + 1) * g_t, h = (z->y2 - z->y1 + 1) * g_t;
        gfx_fill_rect(scr, x, y, w, 2, 0x60A0FF); gfx_fill_rect(scr, x, y + h - 2, w, 2, 0x60A0FF);
        gfx_fill_rect(scr, x, y, 2, h, 0x60A0FF); gfx_fill_rect(scr, x + w - 2, y, 2, h, 0x60A0FF);
        gfx_text(scr, x + 4, y + 4, z->name, 0x60A0FF, 1);
    }
#undef AT
}

int main(int argc, char **argv)
{
    if (argc > 1 && argc < 4) { fprintf(stderr, "uso: %s [dir mx my] [--world WxH] [--tileset f.bmp] [--tile N]\n", argv[0]); return 1; }
    const char *dir = "data/maps", *tileset = "tiles.bmp";
    int mx = 0, my = 0, ww = 4, wh = 4;
    if (argc >= 4) { dir = argv[1]; mx = atoi(argv[2]); my = atoi(argv[3]); }
    else plat_chdir_app_root(argv[0], "data/maps");   /* senza argomenti: il mondo del progetto, mappa 0 0 */
    long frames = -1;
    int tile_arg = 0;
    const char *shot = NULL;
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--world") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &ww, &wh);
        else if (!strcmp(argv[i], "--tileset") && i + 1 < argc) tileset = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--tile") && i + 1 < argc) tile_arg = atoi(argv[++i]);
    }
    int world_given = 0;
    for (int i = 4; i < argc; i++) world_given |= !strcmp(argv[i], "--world");
    if (!world_given) {                                /* dimensioni del mondo da world.cfg, se c'e' */
        static config wcfg;
        char wp[320];
        snprintf(wp, sizeof wp, "%s/world.cfg", dir);
        if (cfg_load(&wcfg, wp) == 0) { ww = cfg_get_int(&wcfg, "world_w", ww); wh = cfg_get_int(&wcfg, "world_h", wh); }
    }
    altworld *w = world_open(dir, ww, wh, tile_arg);
    if (w) g_t = w->tile;
    if (!w) { fprintf(stderr, "mondo non valido\n"); return 1; }

    static altmap m;
    altmap *existing = world_map(w, mx, my);
    if (existing) m = *existing;
    else {
        int n = map_extend(w, mx, my, &m, g_t, tileset);
        printf("nuova mappa (%d,%d): %d bordi copiati dai vicini\n", mx, my, n);
    }
    char path[320];
    snprintf(path, sizeof path, "%s/%s", dir, m.tileset_name);
    gfx_image *ts = gfx_load_bmp(path);
    if (!ts) { fprintf(stderr, "tileset %s non trovato\n", path); return 1; }
    int cols = ts->w / g_t;

    gfx_image *scr = gfx_create(SCR_W, SCR_H);
    {
        char fb[320], fm[320];
        snprintf(fb, sizeof fb, "%s/font.bmp", dir); snprintf(fm, sizeof fm, "%s/font.txt", dir);
        g_font = font_load(fb, fm);
        gfx_hooks h = { ed_text, ed_width, NULL, NULL };
        if (g_font) gfx_set_hooks(&h);
    }
    plat_window *win = plat_window_open(SCR_W, SCR_H, "altworld - editor mappe");
    if (!win) { fprintf(stderr, "finestra non disponibile\n"); return 1; }

    static evfile evf;
    char evpath[320];
    snprintf(evpath, sizeof evpath, "%s/map_%d_%d.ev", dir, mx, my);
    int evrc = ev_load(&evf, evpath);
    if (evrc > 0) fprintf(stderr, "%s: riga %d non valida, ignorata dal punto in poi\n", evpath, evrc);
    int ox = mx * MAP_W, oy = my * MAP_H;              /* il file eventi usa coordinate globali */
    int mode = MODE_TILE, res_kind = 0, prop = 1, zone_pending = 0, zx = 0, zy = 0;

    int layer = 0, tile = 1, camx = 0, camy = 0, held = 0, running = 1;
    long n = 0;
    while (running && (frames < 0 || n++ < frames)) {
        plat_event ev;
        while (plat_window_poll(win, &ev)) {
            if (ev.type == PLAT_EV_CLOSE) running = 0;
            if (ev.type == PLAT_EV_KEY_DOWN) {
                if (ev.key == PLAT_KEY_ESC) running = 0;
                else if (ev.key >= '0' && ev.key <= '5') layer = ev.key - '0';
                else if (ev.key == PLAT_KEY_LEFT && camx > 0) camx -= g_t;
                else if (ev.key == PLAT_KEY_RIGHT && camx < MAP_W * g_t - (SCR_W - PAL_W)) camx += g_t;
                else if (ev.key == PLAT_KEY_UP && camy > 0) camy -= g_t;
                else if (ev.key == PLAT_KEY_DOWN && camy < MAP_H * g_t - SCR_H) camy += g_t;
                else if (ev.key == 's') {
                    if (world_save_map(w, mx, my, &m) == 0 && ev_save(&evf, evpath) == 0)
                        printf("salvate map_%d_%d.map e map_%d_%d.ev\n", mx, my, mx, my);
                    else fprintf(stderr, "salvataggio fallito\n");
                }
                else if (ev.key == 't') mode = MODE_TILE;
                else if (ev.key == 'b') mode = MODE_BLOCK;
                else if (ev.key == 'g') mode = MODE_GARDEN;
                else if (ev.key == 'r') { if (mode == MODE_RESOURCE) res_kind = (res_kind + 1) % 3; mode = MODE_RESOURCE; }
                else if (ev.key == 'p') mode = MODE_DOOR;
                else if (ev.key == 'z') { mode = MODE_ZONE; zone_pending = 0; }
                else if (ev.key == '+' || ev.key == '=') prop++;
                else if ((ev.key == '-') && prop > 1) prop--;
            }
            if (ev.type == PLAT_EV_MOUSE_DOWN) held = ev.button;
            if (ev.type == PLAT_EV_MOUSE_UP) held = 0;
            if ((ev.type == PLAT_EV_MOUSE_DOWN || ev.type == PLAT_EV_MOUSE_MOVE) && held) {
                if (ev.x >= SCR_W - PAL_W) {
                    int px = (ev.x - (SCR_W - PAL_W)) / g_t, py = ev.y / g_t;
                    int id = py * (PAL_W / g_t) + px + 1;
                    if (held == 1 && px < cols && id <= cols * (ts->h / g_t)) tile = id;
                } else if (mode == MODE_TILE) {
                    map_set_tile(&m, layer, (ev.x + camx) / g_t, (ev.y + camy) / g_t, held == 3 ? 0 : tile);
                } else if (ev.type == PLAT_EV_MOUSE_DOWN) {
                    int x = (ev.x + camx) / g_t, y = (ev.y + camy) / g_t;
                    if (x >= MAP_W || y >= MAP_H) continue;
                    if (mode == MODE_ZONE) {
                        if (held == 3) { ev_safezone_remove_at(&evf, ox + x, oy + y); zone_pending = 0; }
                        else if (!zone_pending) { zx = ox + x; zy = oy + y; zone_pending = 1; }
                        else {
                            char nm[24];
                            snprintf(nm, sizeof nm, "zona%d", evf.n_safezones + 1);   /* rinominabile nel file */
                            ev_safezone_add(&evf, zx, zy, ox + x, oy + y, nm);
                            zone_pending = 0;
                        }
                    } else ev_click(&evf, mode, ox + x, oy + y, held == 3, res_kind, prop);
                }
            }
        }
        gfx_clear(scr, 0x202020);
        for (int l = 0; l < MAP_LAYERS; l++)
            for (int y = 0; y < MAP_H; y++)
                for (int x = 0; x < MAP_W; x++) {
                    int id = m.t[l][y][x];
                    if (!id) continue;
                    int i = id - 1;
                    gfx_blit(scr, x * g_t - camx, y * g_t - camy, ts, (i % cols) * g_t, (i / cols) * g_t, g_t, g_t);
                }
        draw_events(scr, &evf, ox, oy, camx, camy);
        gfx_fill_rect(scr, SCR_W - PAL_W, 0, PAL_W, SCR_H, 0x404048);
        for (int i = 0; i < cols * (ts->h / g_t); i++) {
            int px = SCR_W - PAL_W + (i % (PAL_W / g_t)) * g_t, py = (i / (PAL_W / g_t)) * g_t;
            gfx_blit(scr, px, py, ts, (i % cols) * g_t, (i / cols) * g_t, g_t, g_t);
            if (i + 1 == tile) gfx_fill_rect(scr, px, py + g_t - 4, g_t, 4, 0xFFFF00);
        }
        gfx_fill_rect(scr, SCR_W - PAL_W + layer * 24 + 4, SCR_H - 14, 16, 8, 0x00FF00);   /* livello attivo */
        {
            char st[64];
            snprintf(st, sizeof st, "modo: %s", MODE_NAME[mode]);
            gfx_text(scr, SCR_W - PAL_W + 4, SCR_H - 54, st, 0xFFFFFF, 1);
            if (mode == MODE_RESOURCE) snprintf(st, sizeof st, "risorsa: %s", RES_KIND[res_kind]);
            else if (mode == MODE_DOOR) snprintf(st, sizeof st, "proprieta': %d", prop);
            else if (mode == MODE_ZONE) snprintf(st, sizeof st, zone_pending ? "secondo angolo" : "primo angolo");
            else snprintf(st, sizeof st, "livello: %d", layer);
            gfx_text(scr, SCR_W - PAL_W + 4, SCR_H - 36, st, 0xFFFFFF, 1);
        }
        plat_window_present(win, scr->px);
        plat_sleep_ms(16);
    }
    if (shot) gfx_save_bmp(scr, shot);
    plat_window_close(win);
    gfx_destroy(scr);
    gfx_destroy(ts);
    gfx_set_hooks(NULL);
    if (g_font) font_free(g_font);
    world_close(w);
    return 0;
}
