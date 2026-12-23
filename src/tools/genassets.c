/* genassets.c - genera asset segnaposto (tileset, sprite, mappe) in una directory.
 *   genassets dir [lato]   lato del riquadro in pixel (32 predefinito; la grafica definitiva usa 64:
 *                          riquadri 64x64, personaggi 64x128, 4 direzioni x 3 frame). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/map.h"
#include "../engine/sprite.h"

static const uint32_t DIRCOL[4] = { 0xC04040, 0x4040C0, 0xC0C040, 0x40C0C0 };
static int T = 32;                     /* lato del riquadro; le misure sotto sono scritte per 32 */
#define K(v) ((v) * T / 32)

static void make_char(const char *path, int helmet_only)
{
    int w = 3 * T;
    gfx_image *im = gfx_create(w, 8 * T);
    for (int d = 0; d < 4; d++)
        for (int f = 0; f < 3; f++) {
            int ox = f * T, oy = d * 2 * T;
            for (int y = K(8); y < K(56); y++)
                for (int x = K(8); x < K(24); x++) {
                    int head = y < K(20);
                    if (helmet_only && !head) continue;
                    uint32_t c = helmet_only ? 0xFFFFFF : DIRCOL[d] - (uint32_t)f * 0x101010;
                    im->px[(size_t)(oy + y) * w + ox + x] = 0xFF000000u | c;
                }
        }
    gfx_save_bmp(im, path);
    gfx_destroy(im);
}

static void make_tiles(const char *path)
{
    static const uint32_t col[4] = { 0x30A040, 0x704010, 0x0A6020, 0x38B048 };
    int w = 4 * T;
    gfx_image *im = gfx_create(w, T);
    for (int i = 0; i < 4; i++) gfx_fill_rect(im, i * T, 0, T, T, col[i]);
    for (int y = 0; y < K(4); y++)            /* angoli trasparenti sulla chioma */
        for (int x = 0; x < K(4); x++) {
            im->px[(size_t)y * w + 2 * T + x] = 0;
            im->px[(size_t)y * w + 3 * T - 1 - x] = 0;
        }
    gfx_save_bmp(im, path);
    gfx_destroy(im);
}

static void make_map(const char *path, int ground, int with_tree)
{
    altmap m;
    memset(&m, 0, sizeof m);
    m.tile = T;
    strcpy(m.tileset_name, "tiles.bmp");
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) m.t[0][y][x] = (uint16_t)ground;
    if (with_tree) {
        m.t[3][10][10] = 2;                       /* tronco */
        m.t[4][9][9] = m.t[4][9][10] = m.t[4][9][11] = 3;   /* chioma */
        m.t[4][8][10] = 3;
    }
    if (map_save(&m, path) != 0) perror(path);
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) { fprintf(stderr, "uso: %s dir [lato]\n", argv[0]); return 1; }
    if (argc == 3) T = atoi(argv[2]);
    if (T < 8 || T > 256 || T % 8) { fprintf(stderr, "lato non valido (8-256, multiplo di 8)\n"); return 1; }
    char p[300];
    snprintf(p, sizeof p, "%s/tiles.bmp", argv[1]);   make_tiles(p);
    snprintf(p, sizeof p, "%s/body.bmp", argv[1]);    make_char(p, 0);
    snprintf(p, sizeof p, "%s/helmet.bmp", argv[1]);  make_char(p, 1);
    snprintf(p, sizeof p, "%s/map_0_0.map", argv[1]); make_map(p, 1, 1);
    snprintf(p, sizeof p, "%s/map_1_0.map", argv[1]); make_map(p, 4, 0);
    return 0;
}
