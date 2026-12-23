/* actor.h - entita' che si muove sulla griglia con scorrimento fluido. */
#ifndef ALTW_ACTOR_H
#define ALTW_ACTOR_H

#include "map.h"
#include "sprite.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct actor actor;
/* Decide se l'attore puo' entrare nel riquadro globale (gx,gy). */
typedef int (*walkable_fn)(void *ctx, int gx, int gy);

struct actor {
    int gx, gy;            /* riquadro occupato (a movimento finito) */
    int dir;               /* sprite_dir */
    int frame;             /* frame di animazione 0..2 */
    int moving;            /* 1 durante lo spostamento */
    int progress;          /* pixel percorsi verso il riquadro successivo */
    int step_px;           /* velocita' in pixel per aggiornamento */
    paperdoll doll;
    unsigned anim_ticks;
    int has_pix, pix_x, pix_y;   /* posizione in pixel imposta dal chiamante (client: interpolazione) */
};

ENG_API void actor_init(actor *a, int gx, int gy, int tile);
/* Avvia un passo se fermo e il riquadro e' libero. Ritorna 1 se parte. */
ENG_API int  actor_move(actor *a, int dir, walkable_fn ok, void *ctx);
/* Avanza il movimento di un tick. Ritorna 1 quando arriva a destinazione. */
ENG_API int  actor_update(actor *a, int tile);
/* Posizione in pixel del vertice alto-sinistro del riquadro occupato, scorrimento incluso. */
ENG_API void actor_pixel_pos(const actor *a, int tile, int *px, int *py);

#ifdef __cplusplus
}
#endif
#endif
