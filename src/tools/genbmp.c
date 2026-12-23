/* genbmp.c - genera un BMP 24 bit di test (sprite con sfondo magenta). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static void w32(FILE *f, uint32_t v) { fputc(v, f); fputc(v >> 8, f); fputc(v >> 16, f); fputc(v >> 24, f); }
static void w16(FILE *f, uint16_t v) { fputc(v, f); fputc(v >> 8, f); }

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "uso: %s out.bmp\n", argv[0]); return 1; }
    enum { W = 96, H = 64 };
    FILE *f = fopen(argv[1], "wb");
    if (!f) { perror(argv[1]); return 1; }
    uint32_t stride = (W * 3 + 3) & ~3u, size = 54 + stride * H;
    fputs("BM", f); w32(f, size); w32(f, 0); w32(f, 54);
    w32(f, 40); w32(f, W); w32(f, H); w16(f, 1); w16(f, 24);
    w32(f, 0); w32(f, stride * H); w32(f, 2835); w32(f, 2835); w32(f, 0); w32(f, 0);
    for (int y = H - 1; y >= 0; y--) {
        uint32_t n = 0;
        for (int x = 0; x < W; x++) {
            int cx = x % 32, fr = x / 32;
            uint8_t r = 255, g = 0, b = 255;               /* colore chiave */
            if (cx >= 8 && cx < 24 && y >= 8 && y < 56) {   /* sagoma */
                r = (uint8_t)(60 + fr * 80); g = (uint8_t)(200 - fr * 60); b = 80;
                if (y < 20) { r = 240; g = 200; b = 160; }  /* testa */
            }
            fputc(b, f); fputc(g, f); fputc(r, f); n += 3;
        }
        while (n++ < stride) fputc(0, f);
    }
    fclose(f);
    return 0;
}
