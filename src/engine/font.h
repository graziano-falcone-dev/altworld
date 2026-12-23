/* font.h - carattere con antialiasing da atlante (scripts/art_font.py): bmp 16x6 celle, copertura in scala di
 * grigi, e file di metriche. Disegno a piena risoluzione con ombra. */
#ifndef ALTW_FONT_H
#define ALTW_FONT_H

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    gfx_image *atlas;
    int cw, ch, ascent, cap;     /* cella, ascesa, altezza delle maiuscole */
    int adv[95];                 /* avanzamento di ' '..'~' */
} gfx_font;

ENG_API gfx_font *font_load(const char *bmp_path, const char *metrics_path);
ENG_API void      font_free(gfx_font *f);
/* (x, y) = vertice alto-sinistro delle maiuscole. shadow: ombra scura in basso a destra. Ritorna la larghezza. */
ENG_API int       font_draw(gfx_image *dst, const gfx_font *f, int x, int y, const char *s, uint32_t rgb, int shadow);
ENG_API int       font_width(const gfx_font *f, const char *s);

/* Agganci per deviare gfx_text/gfx_text_width/gfx_fill_rect (es. testo dell'interfaccia rimandato a dopo
 * l'ingrandimento). Con hook NULL si torna al comportamento normale. */
typedef struct {
    int  (*text)(void *ctx, gfx_image *dst, int x, int y, const char *s, uint32_t rgb, int scale);  /* <0: non gestito */
    int  (*width)(void *ctx, const char *s, int scale);                                             /* <0: non gestito */
    void (*fill)(void *ctx, gfx_image *dst, int x, int y, int w, int h, uint32_t rgb);              /* solo notifica */
    void *ctx;
} gfx_hooks;
ENG_API void gfx_set_hooks(const gfx_hooks *h);
/* Rettangolo con alfa (0xAARRGGBB scritto cosi' com'e': per strati da mescolare poi con gfx_blit_scaled). */
ENG_API void gfx_fill_argb(gfx_image *dst, int x, int y, int w, int h, uint32_t argb);
/* Pannello dell'interfaccia: fondo scuro semitrasparente a gradiente, bordo bronzo smussato, borchie agli angoli. */
ENG_API void gfx_panel(gfx_image *dst, int x, int y, int w, int h);
/* Barra di selezione di una riga (rosso scuro con filo d'oro). */
ENG_API void gfx_select_bar(gfx_image *dst, int x, int y, int w, int h);
ENG_API const gfx_hooks *gfx_get_hooks(void);

#ifdef __cplusplus
}
#endif
#endif
