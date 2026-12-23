/* bmp.c - caricatore BMP non compresso con colore chiave. */
#include "engine.h"

#include <stdio.h>
#include <string.h>

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t make_px(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t rgb = (uint32_t)r << 16 | (uint32_t)g << 8 | b;
    return rgb == GFX_COLORKEY ? 0u : (0xFF000000u | rgb);
}

gfx_image *gfx_load_bmp(const char *path)
{
    size_t size = 0;
    uint8_t *f = plat_file_read(path, &size);
    if (!f) return NULL;

    gfx_image *img = NULL;
    if (size < 54 || f[0] != 'B' || f[1] != 'M') goto out;

    uint32_t data_off = rd32(f + 10);
    uint32_t hdr_size = rd32(f + 14);
    if (hdr_size < 40 || 14 + hdr_size > size) goto out;
    int32_t  w   = (int32_t)rd32(f + 18);
    int32_t  h   = (int32_t)rd32(f + 22);
    uint16_t bpp = rd16(f + 28);
    uint32_t cmp = rd32(f + 30);
    uint32_t ncol = rd32(f + 46);
    if (cmp != 0 || (bpp != 8 && bpp != 24 && bpp != 32)) goto out;
    int top_down = h < 0;
    if (top_down) h = -h;
    if (w <= 0 || h <= 0) goto out;

    size_t stride = (((size_t)w * bpp + 31) / 32) * 4;
    if (data_off > size || stride * (size_t)h > size - data_off) goto out;

    const uint8_t *pal = f + 14 + hdr_size;
    if (bpp == 8) {
        if (ncol == 0 || ncol > 256) ncol = 256;
        if (14 + hdr_size + (size_t)ncol * 4 > size) goto out;
    }

    img = gfx_create(w, h);
    if (!img) goto out;

    for (int y = 0; y < h; y++) {
        const uint8_t *row = f + data_off + stride * (size_t)(top_down ? y : h - 1 - y);
        uint32_t *dst = img->px + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            if (bpp == 8) {
                uint8_t idx = row[x];
                if (idx >= ncol) idx = 0;
                const uint8_t *c = pal + (size_t)idx * 4;
                dst[x] = make_px(c[2], c[1], c[0]);
            } else {
                const uint8_t *c = row + (size_t)x * (bpp / 8);
                dst[x] = make_px(c[2], c[1], c[0]);
            }
        }
    }
out:
    plat_free(f);
    return img;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

int gfx_save_bmp(const gfx_image *img, const char *path)
{
    size_t stride = ((size_t)img->w * 3 + 3) & ~(size_t)3;
    size_t total = 54 + stride * (size_t)img->h;
    uint8_t *buf = plat_calloc(total);
    if (!buf) return -1;
    buf[0] = 'B'; buf[1] = 'M';
    put32(buf + 2, (uint32_t)total); put32(buf + 10, 54); put32(buf + 14, 40);
    put32(buf + 18, (uint32_t)img->w); put32(buf + 22, (uint32_t)img->h);
    buf[26] = 1; buf[28] = 24;
    put32(buf + 34, (uint32_t)(stride * (size_t)img->h));
    for (int y = 0; y < img->h; y++) {
        uint8_t *row = buf + 54 + stride * (size_t)(img->h - 1 - y);
        for (int x = 0; x < img->w; x++) {
            uint32_t c = img->px[(size_t)y * img->w + x];
            if (!(c >> 24)) c = GFX_COLORKEY;
            row[x * 3] = c; row[x * 3 + 1] = c >> 8; row[x * 3 + 2] = c >> 16;
        }
    }
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(buf, 1, total, f) == total;
    if (f) ok = (fclose(f) == 0) && ok;
    plat_free(buf);
    return ok ? 0 : -1;
}
