/* text.c - font bitmap 3x5 incorporato per HUD e menu (ASCII; le minuscole usano le maiuscole). */
#include "font.h"
#include "engine.h"

#include <string.h>

/* Ogni glifo: 5 righe da 3 bit (bit 2 = colonna sinistra). */
static const struct { char c; unsigned char r[5]; } FONT[] = {
    { '0', { 7, 5, 5, 5, 7 } }, { '1', { 2, 6, 2, 2, 7 } }, { '2', { 7, 1, 7, 4, 7 } }, { '3', { 7, 1, 7, 1, 7 } },
    { '4', { 5, 5, 7, 1, 1 } }, { '5', { 7, 4, 7, 1, 7 } }, { '6', { 7, 4, 7, 5, 7 } }, { '7', { 7, 1, 2, 2, 2 } },
    { '8', { 7, 5, 7, 5, 7 } }, { '9', { 7, 5, 7, 1, 7 } },
    { 'A', { 2, 5, 7, 5, 5 } }, { 'B', { 6, 5, 6, 5, 6 } }, { 'C', { 3, 4, 4, 4, 3 } }, { 'D', { 6, 5, 5, 5, 6 } },
    { 'E', { 7, 4, 6, 4, 7 } }, { 'F', { 7, 4, 6, 4, 4 } }, { 'G', { 3, 4, 5, 5, 3 } }, { 'H', { 5, 5, 7, 5, 5 } },
    { 'I', { 7, 2, 2, 2, 7 } }, { 'J', { 1, 1, 1, 5, 2 } }, { 'K', { 5, 5, 6, 5, 5 } }, { 'L', { 4, 4, 4, 4, 7 } },
    { 'M', { 5, 7, 7, 5, 5 } }, { 'N', { 6, 5, 5, 5, 5 } }, { 'O', { 2, 5, 5, 5, 2 } }, { 'P', { 6, 5, 6, 4, 4 } },
    { 'Q', { 2, 5, 5, 6, 3 } }, { 'R', { 6, 5, 6, 5, 5 } }, { 'S', { 3, 4, 2, 1, 6 } }, { 'T', { 7, 2, 2, 2, 2 } },
    { 'U', { 5, 5, 5, 5, 7 } }, { 'V', { 5, 5, 5, 5, 2 } }, { 'W', { 5, 5, 7, 7, 5 } }, { 'X', { 5, 5, 2, 5, 5 } },
    { 'Y', { 5, 5, 2, 2, 2 } }, { 'Z', { 7, 1, 2, 4, 7 } },
    { '.', { 0, 0, 0, 0, 2 } }, { ',', { 0, 0, 0, 2, 4 } }, { ':', { 0, 2, 0, 2, 0 } }, { ';', { 0, 2, 0, 2, 4 } },
    { '!', { 2, 2, 2, 0, 2 } }, { '?', { 6, 1, 2, 0, 2 } }, { '\'', { 2, 2, 0, 0, 0 } }, { '-', { 0, 0, 7, 0, 0 } },
    { '+', { 0, 2, 7, 2, 0 } }, { '/', { 1, 1, 2, 4, 4 } }, { '%', { 5, 1, 2, 4, 5 } }, { '(', { 1, 2, 2, 2, 1 } },
    { ')', { 4, 2, 2, 2, 4 } }, { '=', { 0, 7, 0, 7, 0 } }, { '_', { 0, 0, 0, 0, 7 } }, { '<', { 1, 2, 4, 2, 1 } },
    { '>', { 4, 2, 1, 2, 4 } }, { '*', { 0, 5, 2, 5, 0 } }, { '#', { 5, 7, 5, 7, 5 } }, { '[', { 3, 2, 2, 2, 3 } },
    { ']', { 6, 2, 2, 2, 6 } }, { '@', { 7, 5, 7, 4, 7 } },
};

static const unsigned char *glyph(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (size_t i = 0; i < sizeof FONT / sizeof FONT[0]; i++) if (FONT[i].c == c) return FONT[i].r;
    return NULL;
}

int gfx_text(gfx_image *dst, int x, int y, const char *s, uint32_t rgb, int scale)
{
    const gfx_hooks *hk = gfx_get_hooks();
    if (hk && hk->text) { int r = hk->text(hk->ctx, dst, x, y, s, rgb, scale); if (r >= 0) return r; }
    if (scale < 1) scale = 1;
    int x0 = x;
    for (; *s; s++) {
        const unsigned char *g = glyph(*s);
        if (g)
            for (int r = 0; r < 5; r++)
                for (int col = 0; col < 3; col++)
                    if (g[r] & (4 >> col)) gfx_fill_rect(dst, x + col * scale, y + r * scale, scale, scale, rgb);
        x += 4 * scale;
    }
    return x - x0;
}

int gfx_text_width(const char *s, int scale)
{
    const gfx_hooks *hk = gfx_get_hooks();
    if (hk && hk->width) { int r = hk->width(hk->ctx, s, scale); if (r >= 0) return r; }
    return (int)strlen(s) * 4 * (scale < 1 ? 1 : scale);
}
