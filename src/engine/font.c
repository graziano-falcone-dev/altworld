#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gfx_hooks g_hooks;
static int g_hooks_on;

void gfx_set_hooks(const gfx_hooks *h)
{
    if (h) { g_hooks = *h; g_hooks_on = 1; }
    else { memset(&g_hooks, 0, sizeof g_hooks); g_hooks_on = 0; }
}

const gfx_hooks *gfx_get_hooks(void) { return g_hooks_on ? &g_hooks : NULL; }

gfx_font *font_load(const char *bmp_path, const char *metrics_path)
{
    FILE *fp = fopen(metrics_path, "r");
    if (!fp) return NULL;
    gfx_font *f = calloc(1, sizeof *f);
    int ok = f && fscanf(fp, "%d %d %d %d", &f->cw, &f->ch, &f->ascent, &f->cap) == 4;
    for (int i = 0; ok && i < 95; i++) ok = fscanf(fp, "%d", &f->adv[i]) == 1;
    fclose(fp);
    if (ok) f->atlas = gfx_load_bmp(bmp_path);
    if (!ok || !f->atlas || f->cw <= 0 || f->ch <= 0 || f->atlas->w < 16 * f->cw || f->atlas->h < 6 * f->ch) {
        font_free(f);
        return NULL;
    }
    return f;
}

void font_free(gfx_font *f)
{
    if (!f) return;
    gfx_destroy(f->atlas);
    free(f);
}

int font_width(const gfx_font *f, const char *s)
{
    int w = 0;
    for (; *s; s++) {
        unsigned c = (unsigned char)*s;
        w += c >= 32 && c < 127 ? f->adv[c - 32] : f->adv[0];
    }
    return w;
}

static inline void put(gfx_image *d, int x, int y, uint32_t rgb, int a)
{
    if (x < 0 || y < 0 || x >= d->w || y >= d->h || a <= 0) return;
    uint32_t *p = &d->px[(size_t)y * d->w + x], q = *p;
    if (a >= 255) { *p = 0xFF000000u | (rgb & 0xFFFFFF); return; }
    int r = (int)((q >> 16) & 255), g = (int)((q >> 8) & 255), b = (int)(q & 255);
    r += (((int)((rgb >> 16) & 255) - r) * a) / 255;
    g += (((int)((rgb >> 8) & 255) - g) * a) / 255;
    b += (((int)(rgb & 255) - b) * a) / 255;
    *p = 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

static void glyphs(gfx_image *dst, const gfx_font *f, int x, int y, const char *s, uint32_t rgb)
{
    for (; *s; s++) {
        unsigned c = (unsigned char)*s;
        if (c < 32 || c >= 127) c = '?';
        int i = (int)c - 32, sx = (i % 16) * f->cw, sy = (i / 16) * f->ch;
        for (int yy = 0; yy < f->ch; yy++)
            for (int xx = 0; xx < f->cw; xx++) {
                uint32_t p = f->atlas->px[(size_t)(sy + yy) * f->atlas->w + sx + xx];
                int a = (int)((p >> 8) & 255);                   /* copertura (canale verde) */
                if (a) put(dst, x + xx - 1, y + yy, rgb, a);
            }
        x += f->adv[i];
    }
}

int font_draw(gfx_image *dst, const gfx_font *f, int x, int y, const char *s, uint32_t rgb, int shadow)
{
    int top = y - (f->ascent - f->cap);                         /* y indica la cima delle maiuscole */
    if (shadow) glyphs(dst, f, x + 1, top + 1, s, 0x000000);
    glyphs(dst, f, x, top, s, rgb);
    return font_width(f, s);
}

void gfx_fill_argb(gfx_image *dst, int x, int y, int w, int h, uint32_t argb)
{
    if (g_hooks_on && g_hooks.fill && (argb >> 24) >= 0xC0) g_hooks.fill(g_hooks.ctx, dst, x, y, w, h, argb);
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w, y1 = y + h > dst->h ? dst->h : y + h;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) dst->px[(size_t)j * dst->w + i] = argb;
}

void gfx_panel(gfx_image *dst, int x, int y, int w, int h)
{
    if (w < 6 || h < 6) return;
    /* fondo di cuoio scuro: gradiente, macchie larghe e grana fine (stesso disegno a ogni fotogramma) */
    if (g_hooks_on && g_hooks.fill) g_hooks.fill(g_hooks.ctx, dst, x, y, w, h, 0xE8000000u);
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= dst->h) continue;
        int k = h > 1 ? j * 255 / (h - 1) : 0;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            if (xx < 0 || xx >= dst->w) continue;
            uint32_t hs = (uint32_t)(xx / 7) * 2654435761u ^ (uint32_t)(yy / 5) * 40503u;
            uint32_t hf = (uint32_t)xx * 374761393u + (uint32_t)yy * 668265263u;
            hf = (hf ^ (hf >> 13)) * 1274126177u;
            int v = 30 - 14 * k / 255 + (int)((hs >> 7) % 5) - 2 + (int)((hf >> 9) % 5) - 2;
            if (v < 4) v = 4;
            dst->px[(size_t)yy * dst->w + xx] = 0xEC000000u | (uint32_t)(v + 4) << 16 | (uint32_t)v << 8 | (uint32_t)(v * 3 / 4);
        }
    }
    gfx_fill_argb(dst, x, y, w, 1, 0xFF0A0806);                 /* bordo esterno scuro */
    gfx_fill_argb(dst, x, y + h - 1, w, 1, 0xFF0A0806);
    gfx_fill_argb(dst, x, y, 1, h, 0xFF0A0806);
    gfx_fill_argb(dst, x + w - 1, y, 1, h, 0xFF0A0806);
    gfx_fill_argb(dst, x + 1, y + 1, w - 2, 1, 0xFFA8844A);     /* bronzo: luce in alto a sinistra */
    gfx_fill_argb(dst, x + 1, y + 1, 1, h - 2, 0xFFA8844A);
    gfx_fill_argb(dst, x + 1, y + h - 2, w - 2, 1, 0xFF5A4226);
    gfx_fill_argb(dst, x + w - 2, y + 1, 1, h - 2, 0xFF5A4226);
    gfx_fill_argb(dst, x + 2, y + 2, w - 4, 1, 0xFF2A2016);     /* incavo interno */
    gfx_fill_argb(dst, x + 2, y + 2, 1, h - 4, 0xFF2A2016);
    if (w > 40 && h > 40) {                                     /* filetto interno inciso */
        gfx_fill_argb(dst, x + 3, y + 3, w - 6, 1, 0x803A2C1C);
        gfx_fill_argb(dst, x + 3, y + h - 4, w - 6, 1, 0x803A2C1C);
        gfx_fill_argb(dst, x + 3, y + 3, 1, h - 6, 0x803A2C1C);
        gfx_fill_argb(dst, x + w - 4, y + 3, 1, h - 6, 0x803A2C1C);
    }
    static const int cx[4] = { 0, 1, 0, 1 }, cy[4] = { 0, 0, 1, 1 };
    for (int i = 0; i < 4; i++) {                               /* borchie */
        int bx = cx[i] ? x + w - 5 : x + 1, by = cy[i] ? y + h - 5 : y + 1;
        gfx_fill_argb(dst, bx, by, 4, 4, 0xFF3A2A16);
        gfx_fill_argb(dst, bx + 1, by + 1, 2, 2, 0xFFE0B860);
        gfx_fill_argb(dst, bx + 1, by + 1, 1, 1, 0xFFFFF0B0);
    }
}

void gfx_select_bar(gfx_image *dst, int x, int y, int w, int h)
{
    gfx_fill_argb(dst, x, y, w, h, 0xD8581C14);
    gfx_fill_argb(dst, x, y, w, 1, 0xFF8A3A24);
    gfx_fill_argb(dst, x, y + h - 1, w, 1, 0xFF30100A);
    gfx_fill_argb(dst, x, y, 1, h, 0xFFC89850);
}
