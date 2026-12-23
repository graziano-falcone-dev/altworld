#include "sprite.h"
#include <stdio.h>
#include <string.h>

sprite_sheet *sprite_load(const char *path, int fw, int fh, int frames)
{
    if (fw <= 0 || fh <= 0 || frames <= 0) return NULL;
    gfx_image *img = gfx_load_bmp(path);
    if (!img) return NULL;
    if (img->w < fw * frames || img->h < fh * 4) { gfx_destroy(img); return NULL; }
    sprite_sheet *s = plat_alloc(sizeof *s);
    if (!s) { gfx_destroy(img); return NULL; }
    s->img = img; s->fw = fw; s->fh = fh; s->frames = frames; s->ox = 0;
    return s;
}

sprite_sheet *sprite_load_meta(const char *path, int fw, int fh, int frames)
{
    char meta[512];
    const char *dot = strrchr(path, '.');
    int base = dot ? (int)(dot - path) : (int)strlen(path);
    snprintf(meta, sizeof meta, "%.*s.meta", base, path);
    int ox = 0;
    FILE *f = fopen(meta, "r");
    if (f) {
        char line[128];
        int v;
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "frame_w %d", &v) == 1 && v > 0 && v <= 1024) fw = v;
            else if (sscanf(line, "frame_h %d", &v) == 1 && v > 0 && v <= 1024) fh = v;
            else if (sscanf(line, "frames %d", &v) == 1 && v > 0 && v <= 64) frames = v;
            else if (sscanf(line, "anchor_x %d", &v) == 1 && v >= 0 && v <= 512) ox = v;
        }
        fclose(f);
    }
    sprite_sheet *s = sprite_load(path, fw, fh, frames);
    if (s) s->ox = ox;
    return s;
}

void sprite_free(sprite_sheet *s)
{
    if (!s) return;
    gfx_destroy(s->img);
    plat_free(s);
}

sprite_sheet *sprite_tinted(const sprite_sheet *s, uint32_t rgb)
{
    if (!s) return NULL;
    sprite_sheet *t = plat_alloc(sizeof *t);
    if (!t) return NULL;
    *t = *s;
    t->img = gfx_create(s->img->w, s->img->h);
    if (!t->img) { plat_free(t); return NULL; }
    unsigned tr = (rgb >> 16) & 255, tg = (rgb >> 8) & 255, tb = rgb & 255;
    for (size_t i = 0; i < (size_t)s->img->w * s->img->h; i++) {
        uint32_t p = s->img->px[i];
        if (!(p >> 24)) { t->img->px[i] = 0; continue; }
        unsigned r = ((p >> 16) & 255) * tr / 255, g = ((p >> 8) & 255) * tg / 255, b = (p & 255) * tb / 255;
        t->img->px[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    return t;
}

void sprite_draw(gfx_image *dst, int x, int y, const sprite_sheet *s, int dir, int frame)
{
    if (!s || dir < 0 || dir > 3 || frame < 0) return;
    if (frame >= s->frames) frame = s->frames > 1 ? 1 + (frame - 1) % (s->frames - 1) : 0;   /* fogli con meno frame */
    gfx_blit(dst, x - s->ox, y, s->img, frame * s->fw, dir * s->fh, s->fw, s->fh);
}

void paperdoll_draw(gfx_image *dst, int x, int y, const paperdoll *pd, int dir, int frame)
{
    for (int i = 0; i < PD_COUNT; i++)
        if (pd->layer[i]) sprite_draw(dst, x, y, pd->layer[i], dir, frame);
}
