/* test_phase2.c - rendering a livelli, sprite sotto la chioma, bordo mondo. Headless. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "../engine/render.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static int walkable(void *ctx, int gx, int gy)
{
    altworld *w = ctx;
    return world_has_tile(w, gx, gy) && world_tile(w, 3, gx, gy) == 0;
}

static void walk(actor *a, altworld *w, int dir, int steps)
{
    for (int i = 0; i < steps; i++) {
        if (!actor_move(a, dir, walkable, w)) return;
        while (a->moving) actor_update(a, w->tile);
        world_stream(w, a->gx / MAP_W, a->gy / MAP_H);
    }
}

static uint32_t px_at(gfx_image *s, int x, int y) { return s->px[(size_t)y * s->w + x] & 0xFFFFFF; }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "test/assets2";
    altworld *w = world_open(dir, 2, 1, 32);
    CHECK(w != NULL, "world_open");
    world_stream(w, 0, 0);
    CHECK(world_map(w, 1, 0) != NULL, "mappa adiacente est caricata");
    CHECK(world_map(w, 2, 0) == NULL, "fuori dal mondo = NULL");
    CHECK(world_tile(w, 0, 26, 0) == 4, "tile globale oltre il confine di mappa");
    CHECK(world_tile(w, 0, -1, 0) == 0 && !world_has_tile(w, -1, 0), "coordinate negative");

    char p[300];
    snprintf(p, sizeof p, "%s/body.bmp", dir);   sprite_sheet *body = sprite_load(p, 32, 64, 3);
    snprintf(p, sizeof p, "%s/helmet.bmp", dir); sprite_sheet *helm = sprite_load(p, 32, 64, 3);
    CHECK(body && helm, "sprite sheet");

    actor a;
    actor_init(&a, 10, 12, 32);
    a.doll.layer[PD_BODY] = body;
    a.doll.layer[PD_HELMET] = helm;

    /* il tronco blocca: da (10,11) il passo su e' rifiutato ma ci si gira */
    walk(&a, w, DIR_UP, 1);
    CHECK(a.gx == 10 && a.gy == 11, "avanza fino al tronco");
    CHECK(!actor_move(&a, DIR_UP, walkable, w), "tronco blocca");
    CHECK(a.dir == DIR_UP, "si gira anche se bloccato");

    /* sotto la chioma */
    walk(&a, w, DIR_LEFT, 1);
    walk(&a, w, DIR_UP, 2);
    CHECK(a.gx == 9 && a.gy == 9, "raggiunge il riquadro sotto la chioma");

    gfx_image *scr = gfx_create(320, 240);
    int cx = 9 * 32 + 16 - 160, cy = 9 * 32 + 16 - 120;
    gfx_clear(scr, 0);
    const actor *list[1] = { &a };
    render_world(scr, w, cx, cy, list, 1, 32, 64);
    gfx_save_bmp(scr, "test/phase2_canopy.bmp");
    /* sprite: x 9*32-cx = 144.., testa a y = (8*32 - cy)+8.., busto riga 9 coperto dalla chioma */
    int sx = 9 * 32 - cx, sy = 8 * 32 - cy;
    CHECK(px_at(scr, sx + 16, sy + 12) == 0xFFFFFF, "testa visibile sopra la chioma (riga 8, col 9 libera)");
    CHECK(px_at(scr, sx + 16, sy + 40) == 0x0A6020, "busto nascosto dalla chioma");

    /* verso il bordo est: attraversa il confine fra mappe e si ferma alla fine del mondo */
    walk(&a, w, DIR_DOWN, 3);
    walk(&a, w, DIR_RIGHT, 100);
    CHECK(a.gx == 51, "si ferma al bordo del mondo (gx=51)");
    CHECK(world_map(w, 0, 0) != NULL && world_map(w, 1, 0) != NULL, "mappe vicine ancora caricate");
    cx = a.gx * 32 + 16 - 160; cy = a.gy * 32 + 16 - 120;
    gfx_clear(scr, 0);
    render_world(scr, w, cx, cy, list, 1, 32, 64);
    gfx_save_bmp(scr, "test/phase2_border.bmp");
    CHECK(px_at(scr, 160, 110) == 0xC0C040, "sprite al centro schermo al bordo del mondo");

    /* dimensioni come dati: lato del riquadro dalle mappe, fotogrammi dal .meta, strato HUD ingrandito */
    altworld *w2 = world_open(dir, 2, 1, 0);
    CHECK(w2 && w2->tile == 32, "lato del riquadro letto dalle mappe");
    world_close(w2);
    plat_mkdir("build/tmp/t64");
    FILE *f = fopen("build/tmp/t64/map_0_0.map", "w");
    if (f) { fputs("ALTMAP 1\ntile 64\ntileset tiles.bmp\n", f); fclose(f); }
    w2 = world_open("build/tmp/t64", 1, 1, 0);
    CHECK(w2 && w2->tile == 64, "mappe con riquadri da 64");
    world_close(w2);
    gfx_save_bmp(body->img, "build/tmp/t64/body.bmp");
    f = fopen("build/tmp/t64/body.meta", "w");
    if (f) { fputs("frame_w 16\nframes 2\n", f); fclose(f); }
    sprite_sheet *m = sprite_load_meta("build/tmp/t64/body.bmp", 32, 64, 3);
    CHECK(m && m->fw == 16 && m->fh == 64 && m->frames == 2, "metadati dello sprite dal .meta");
    sprite_free(m);
    gfx_image *small = gfx_create(2, 1), *big = gfx_create(8, 4);
    gfx_clear(big, 0x000000);
    gfx_clear_transparent(small);
    gfx_fill_rect(small, 1, 0, 1, 1, 0xFF0000);
    gfx_blit_scaled(big, 0, 0, small, 4);
    CHECK(px_at(big, 0, 0) == 0x000000 && px_at(big, 4, 0) == 0xFF0000 && px_at(big, 7, 3) == 0xFF0000,
          "strato ingrandito x4, i trasparenti non coprono");
    gfx_destroy(small); gfx_destroy(big);

    gfx_destroy(scr); sprite_free(body); sprite_free(helm); world_close(w);
    printf(fails ? "fase 2: %d FALLITI\n" : "fase 2: OK\n", fails);
    return fails != 0;
}
