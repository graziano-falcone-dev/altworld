#include "font.h"
#include "engine.h"

#include <string.h>

gfx_image *gfx_create(int w, int h)
{
    if (w <= 0 || h <= 0 || (size_t)w > 65536 || (size_t)h > 65536) return NULL;
    gfx_image *img = plat_alloc(sizeof *img);
    if (!img) return NULL;
    img->px = plat_calloc((size_t)w * (size_t)h * sizeof(uint32_t));
    if (!img->px) { plat_free(img); return NULL; }
    img->w = w; img->h = h;
    return img;
}

void gfx_destroy(gfx_image *img)
{
    if (!img) return;
    plat_free(img->px);
    plat_free(img);
}

void gfx_clear(gfx_image *dst, uint32_t rgb)
{
    uint32_t c = 0xFF000000u | (rgb & 0xFFFFFFu);
    size_t n = (size_t)dst->w * (size_t)dst->h;
    for (size_t i = 0; i < n; i++) dst->px[i] = c;
}

void gfx_clear_transparent(gfx_image *dst)
{
    memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * sizeof dst->px[0]);
}

void gfx_blit_scaled(gfx_image *dst, int dx, int dy, const gfx_image *src, int k)
{
    if (k < 1) k = 1;
    for (int y = 0; y < src->h; y++)
        for (int x = 0; x < src->w; x++) {
            uint32_t c = src->px[(size_t)y * src->w + x];
            if (!(c >> 24)) continue;
            int x0 = dx + x * k, y0 = dy + y * k;
            uint32_t al = c >> 24;
            if (al < 255) {                                     /* semitrasparente: si mescola */
                for (int j = 0; j < k; j++)
                    for (int i = 0; i < k; i++) {
                        int xx = x0 + i, yy = y0 + j;
                        if (xx < 0 || yy < 0 || xx >= dst->w || yy >= dst->h) continue;
                        uint32_t *p = &dst->px[(size_t)yy * dst->w + xx], q = *p;
                        uint32_t r = (((c >> 16) & 255) * al + ((q >> 16) & 255) * (255 - al)) / 255;
                        uint32_t g = (((c >> 8) & 255) * al + ((q >> 8) & 255) * (255 - al)) / 255;
                        uint32_t b = ((c & 255) * al + (q & 255) * (255 - al)) / 255;
                        *p = 0xFF000000u | r << 16 | g << 8 | b;
                    }
                continue;
            }
            for (int j = 0; j < k; j++) {
                int yy = y0 + j;
                if (yy < 0 || yy >= dst->h) continue;
                for (int i = 0; i < k; i++) {
                    int xx = x0 + i;
                    if (xx >= 0 && xx < dst->w) dst->px[(size_t)yy * dst->w + xx] = c;
                }
            }
        }
}

void gfx_fill_rect(gfx_image *dst, int x, int y, int w, int h, uint32_t rgb)
{
    const gfx_hooks *hk = gfx_get_hooks();
    if (hk && hk->fill) hk->fill(hk->ctx, dst, x, y, w, h, rgb);
    uint32_t c = 0xFF000000u | (rgb & 0xFFFFFFu);
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w;
    int y1 = y + h > dst->h ? dst->h : y + h;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++)
            dst->px[(size_t)j * dst->w + i] = c;
}

void gfx_blit(gfx_image *dst, int dx, int dy,
              const gfx_image *src, int sx, int sy, int sw, int sh)
{
    /* clipping sull'origine */
    if (sx < 0) { dx -= sx; sw += sx; sx = 0; }
    if (sy < 0) { dy -= sy; sh += sy; sy = 0; }
    if (sx + sw > src->w) sw = src->w - sx;
    if (sy + sh > src->h) sh = src->h - sy;
    /* clipping sulla destinazione */
    if (dx < 0) { sx -= dx; sw += dx; dx = 0; }
    if (dy < 0) { sy -= dy; sh += dy; dy = 0; }
    if (dx + sw > dst->w) sw = dst->w - dx;
    if (dy + sh > dst->h) sh = dst->h - dy;
    if (sw <= 0 || sh <= 0) return;

    for (int j = 0; j < sh; j++) {
        const uint32_t *s = src->px + (size_t)(sy + j) * src->w + sx;
        uint32_t *d = dst->px + (size_t)(dy + j) * dst->w + dx;
        for (int i = 0; i < sw; i++)
            if (s[i] >> 24) d[i] = s[i];
    }
}
