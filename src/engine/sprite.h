/* sprite.h - sprite sheet 4 direzioni x N frame e paperdoll. */
#ifndef ALTW_SPRITE_H
#define ALTW_SPRITE_H

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Ordine delle righe del foglio: src_y = dir * fh, src_x = frame * fw. */
typedef enum { DIR_UP = 0, DIR_DOWN = 1, DIR_RIGHT = 2, DIR_LEFT = 3 } sprite_dir;

typedef struct {
    gfx_image *img;
    int fw, fh;       /* riquadro (metadati per asset: non fissi nel motore) */
    int frames;
    int ox;           /* ancoraggio: riquadri piu' larghi del personaggio si disegnano spostati di ox a sinistra */
} sprite_sheet;

/* Layer del paperdoll, dal basso verso l'alto. */
typedef enum {
    PD_BODY = 0, PD_PANTS, PD_BOOTS, PD_CHEST, PD_BRACERS, PD_PAULDRONS, PD_GLOVES, PD_HELMET,
    PD_SHIELD, PD_WEAPON, PD_COUNT
} pd_layer;

typedef struct {
    const sprite_sheet *layer[PD_COUNT];   /* NULL = non equipaggiato */
} paperdoll;

ENG_API sprite_sheet *sprite_load(const char *path, int fw, int fh, int frames);
/* Come sprite_load, ma le dimensioni vengono dal file di metadati accanto all'immagine (stesso nome con
 * estensione .meta: righe "frame_w N", "frame_h N", "frames N"); i valori assenti restano quelli passati. */
ENG_API sprite_sheet *sprite_load_meta(const char *path, int fw, int fh, int frames);
ENG_API void          sprite_free(sprite_sheet *s);
/* Copia del foglio con i colori moltiplicati per rgb (per distinguere mob, NPG e giocatori). */
ENG_API sprite_sheet *sprite_tinted(const sprite_sheet *s, uint32_t rgb);
ENG_API void          sprite_draw(gfx_image *dst, int x, int y, const sprite_sheet *s, int dir, int frame);
ENG_API void          paperdoll_draw(gfx_image *dst, int x, int y, const paperdoll *pd, int dir, int frame);

#ifdef __cplusplus
}
#endif
#endif
