/* engine.h - motore grafico altworld (libreria dinamica libaltengine.so). */
#ifndef ALTW_ENGINE_H
#define ALTW_ENGINE_H

#include <stdint.h>
#include "../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ENG_API PLAT_EXPORT

/* Colore chiave riservato alla trasparenza: magenta puro. */
#define GFX_COLORKEY 0x00FF00FFu

/* Immagine: pixel 0xAARRGGBB, A=0 trasparente, A=255 opaco. */
typedef struct {
    int       w, h;
    uint32_t *px;
} gfx_image;

/* Carica BMP non compresso (8 bit con palette, 24, 32 bit). Ritorna NULL se errore. */
ENG_API gfx_image *gfx_load_bmp(const char *path);
ENG_API gfx_image *gfx_create(int w, int h);
ENG_API void       gfx_destroy(gfx_image *img);

ENG_API void gfx_clear(gfx_image *dst, uint32_t rgb);
ENG_API void gfx_fill_rect(gfx_image *dst, int x, int y, int w, int h, uint32_t rgb);
ENG_API int        gfx_save_bmp(const gfx_image *img, const char *path);  /* 24 bit, trasparenza -> colore chiave */
/* Copia il rettangolo (sx,sy,sw,sh) di src in (dx,dy), saltando i pixel trasparenti. */
ENG_API void gfx_blit(gfx_image *dst, int dx, int dy,
                      const gfx_image *src, int sx, int sy, int sw, int sh);
/* Copia tutta src in (dx,dy) ingrandita di un fattore intero k (pixel nitidi), saltando i trasparenti.
 * Serve per gli strati disegnati a bassa risoluzione (HUD) sopra un mondo a riquadri grandi. */
ENG_API void gfx_blit_scaled(gfx_image *dst, int dx, int dy, const gfx_image *src, int k);
/* Rende trasparente tutta l'immagine (per gli strati sovrapposti). */
ENG_API void gfx_clear_transparent(gfx_image *dst);
/* Testo con il font 3x5 incorporato (cella 4x6 per scala 1). Ritorna la larghezza in pixel. */
ENG_API int  gfx_text(gfx_image *dst, int x, int y, const char *s, uint32_t rgb, int scale);
ENG_API int  gfx_text_width(const char *s, int scale);

#ifdef __cplusplus
}
#endif
#endif
