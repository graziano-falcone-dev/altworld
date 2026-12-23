/* phase1_demo.c - finestra che mostra un BMP trasparente su sfondo.
 * uso: phase1_demo file.bmp [--frames N]  (con --frames esce dopo N frame) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/engine.h"

#define SCR_W 320
#define SCR_H 240

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s file.bmp [--frames N]\n", argv[0]); return 1; }
    long max_frames = -1;
    if (argc >= 4 && strcmp(argv[2], "--frames") == 0) max_frames = atol(argv[3]);

    gfx_image *spr = gfx_load_bmp(argv[1]);
    if (!spr) { fprintf(stderr, "impossibile caricare %s\n", argv[1]); return 1; }
    gfx_image *scr = gfx_create(SCR_W, SCR_H);
    plat_window *win = plat_window_open(SCR_W, SCR_H, "altworld - fase 1");
    if (!scr || !win) { fprintf(stderr, "finestra non disponibile\n"); return 1; }

    int frame = 0, running = 1;
    long n = 0;
    while (running && (max_frames < 0 || n < max_frames)) {
        plat_event ev;
        while (plat_window_poll(win, &ev))
            if (ev.type == PLAT_EV_CLOSE || (ev.type == PLAT_EV_KEY_DOWN && ev.key == 0xff1b))
                running = 0;

        gfx_clear(scr, 0x204060);
        for (int y = 0; y < SCR_H; y += 32)          /* sfondo a scacchi: verifica trasparenza */
            for (int x = (y / 32 % 2) * 32; x < SCR_W; x += 64)
                gfx_fill_rect(scr, x, y, 32, 32, 0x305070);
        gfx_blit(scr, 144, 88, spr, frame * 32, 0, 32, 64);
        plat_window_present(win, scr->px);

        if (++n % 15 == 0) frame = (frame + 1) % 3;
        plat_sleep_ms(33);
    }
    plat_window_close(win);
    gfx_destroy(scr);
    gfx_destroy(spr);
    return 0;
}
