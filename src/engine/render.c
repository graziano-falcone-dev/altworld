#include "render.h"

static int floordiv(int a, int b) { int q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; }

static void draw_tile(gfx_image *dst, altworld *w, int layer, int gx, int gy, int cam_x, int cam_y)
{
    int id = world_tile(w, layer, gx, gy);
    if (!id) return;
    altmap *m = world_map(w, floordiv(gx, MAP_W), floordiv(gy, MAP_H));
    int t = w->tile, i = id - 1;
    gfx_blit(dst, gx * t - cam_x, gy * t - cam_y, m->tileset,
             (i % m->tileset_cols) * t, (i / m->tileset_cols) * t, t, t);
}

/* ---- fusione dei bordi del terreno ----
 * Dove due terreni diversi si toccano (erba e terra battuta, terra e ciottolato...) il terreno "piu' forte"
 * invade quello vicino con un bordo irregolare, invece dello scalino quadrato della griglia. Le trame del
 * tileset sono periodiche sul riquadro, quindi il pixel del vicino si prende alla stessa posizione locale. */
static int ground_rank(int id)
{
    switch (id) {
    case 6: case 57: return 1;                         /* ciottolato, orto */
    case 5: return 2;                                  /* terra battuta */
    case 1: case 7: case 8: case 29: case 30: return 3;           /* erba */
    case 4: case 27: case 28: case 31: case 32: return 4;         /* prato */
    default: return 0;                                 /* il resto (acqua, pavimenti) non si fonde */
    }
}

static uint32_t ghash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Rumore a valori 0..255 su una griglia di passo 2^sh pixel, interpolato. */
static int gnoise(int x, int y, int sh)
{
    int xi = x >> sh, yi = y >> sh, m = (1 << sh) - 1, fx = x & m, fy = y & m, s = 1 << sh;
    int a = (int)(ghash(xi, yi) & 255), b = (int)(ghash(xi + 1, yi) & 255);
    int c = (int)(ghash(xi, yi + 1) & 255), d = (int)(ghash(xi + 1, yi + 1) & 255);
    int top = a + (b - a) * fx / s, bot = c + (d - c) * fx / s;
    return top + (bot - top) * fy / s;
}

static void blend_ground(gfx_image *dst, altworld *w, int gx, int gy, int cam_x, int cam_y)
{
    static const int DX[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, DY[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    int id = world_tile(w, 0, gx, gy), ra = ground_rank(id);
    if (!ra) return;
    int t = w->tile, nb[8], rb[8], any = 0;
    for (int k = 0; k < 8; k++) {
        nb[k] = world_tile(w, 0, gx + DX[k], gy + DY[k]);
        rb[k] = ground_rank(nb[k]);
        if (rb[k] > ra) any = 1; else rb[k] = 0;
    }
    if (!any) return;
    int band = t * 2 / 5;                               /* profondita' massima dell'invasione */
    int ox = gx * t - cam_x, oy = gy * t - cam_y;
    for (int ly = 0; ly < t; ly++) {
        int sy = oy + ly;
        if (sy < 0 || sy >= dst->h) continue;
        for (int lx = 0; lx < t; lx++) {
            int sx = ox + lx;
            if (sx < 0 || sx >= dst->w) continue;
            if (lx >= band && lx < t - band && ly >= band && ly < t - band) { lx = t - band - 1; continue; }
            int wx = gx * t + lx, wy = gy * t + ly;
            /* profondita' del bordo in questo punto: macchie larghe piu' frastagliatura fine */
            int depth = band * (gnoise(wx, wy, 4) * 3 + gnoise(wx + 913, wy + 77, 2)) / (255 * 4);
            int best = -1, bestr = 0;
            for (int k = 0; k < 8; k++) {
                if (!rb[k]) continue;
                int d;
                if (k < 4) d = k == 0 ? ly : k == 1 ? t - 1 - ly : k == 2 ? lx : t - 1 - lx;
                else {                                  /* angolo: distanza dal vertice */
                    int cx = DX[k] < 0 ? lx : t - 1 - lx, cy = DY[k] < 0 ? ly : t - 1 - ly;
                    d = cx > cy ? cx + cy / 2 : cy + cx / 2;
                }
                if (d < depth && rb[k] > bestr) { bestr = rb[k]; best = k; }
            }
            if (best < 0) continue;
            int bid = nb[best] - 1;
            altmap *m = world_map(w, floordiv(gx + DX[best], MAP_W), floordiv(gy + DY[best], MAP_H));
            if (!m || !m->tileset) continue;
            uint32_t p = m->tileset->px[((bid / m->tileset_cols) * t + ly) * m->tileset->w + (bid % m->tileset_cols) * t + lx];
            if (p >> 24) dst->px[sy * dst->w + sx] = p;
        }
    }
}

void render_world(gfx_image *dst, altworld *w, int cam_x, int cam_y,
                  const actor *const *actors, int n, int sprite_w, int sprite_h)
{
    int t = w->tile;
    (void)sprite_w;
    int gx0 = floordiv(cam_x, t), gy0 = floordiv(cam_y, t);
    int gx1 = floordiv(cam_x + dst->w - 1, t), gy1 = floordiv(cam_y + dst->h - 1, t);
    /* i riquadri sotto lo sprite sporgono verso l'alto: includi righe extra sotto */
    int rows_extra = sprite_h / t;

    for (int l = 0; l <= 2; l++) {
        for (int gy = gy0; gy <= gy1; gy++)
            for (int gx = gx0; gx <= gx1; gx++)
                draw_tile(dst, w, l, gx, gy, cam_x, cam_y);
        if (l == 0)
            for (int gy = gy0; gy <= gy1; gy++)
                for (int gx = gx0; gx <= gx1; gx++)
                    blend_ground(dst, w, gx, gy, cam_x, cam_y);
    }

    for (int gy = gy0; gy <= gy1 + rows_extra; gy++) {
        for (int gx = gx0; gx <= gx1; gx++)
            draw_tile(dst, w, 3, gx, gy, cam_x, cam_y);
        for (int i = 0; i < n; i++) {
            int px, py;
            actor_pixel_pos(actors[i], t, &px, &py);
            if (floordiv(py + t / 2, t) != gy) continue;
            /* lo sprite ancora i piedi al fondo del riquadro */
            paperdoll_draw(dst, px - cam_x, py + t - sprite_h - cam_y, &actors[i]->doll,
                           actors[i]->dir, actors[i]->frame);
        }
    }

    for (int l = 4; l < MAP_LAYERS; l++)
        for (int gy = gy0; gy <= gy1 + rows_extra; gy++)
            for (int gx = gx0; gx <= gx1; gx++)
                draw_tile(dst, w, l, gx, gy, cam_x, cam_y);
}
