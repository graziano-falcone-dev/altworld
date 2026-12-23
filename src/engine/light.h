/* light.h - illuminazione dinamica e meteo sopra l'immagine gia' disegnata.
 * Luce ambiente (ora, tempo, interni) piu' sorgenti puntiformi (torcia, fuochi, finestre, candele), con
 * vignettatura e colori smorzati; particelle di pioggia e neve, nebbia e lampi. */
#ifndef ALTW_LIGHT_H
#define ALTW_LIGHT_H

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int    sw, sh;          /* dimensioni dello schermo */
    int    cell;            /* passo della griglia di luce in pixel */
    int    gw, gh;          /* vertici della griglia */
    float *r, *g, *b;       /* luce per vertice */
    float *vig;             /* vignettatura per pixel (1 al centro) */
    float  desat;           /* 0..1: quanto si smorzano i colori */
    float  flash;           /* lampo: luce bianca aggiunta (0..1) */
} lightmap;

ENG_API int  light_init(lightmap *l, int scr_w, int scr_h, int cell, float vignette);
ENG_API void light_free(lightmap *l);
/* Azzera la griglia con la luce ambiente: colore (0xRRGGBB) per livello (1 = piena luce). */
ENG_API void light_begin(lightmap *l, uint32_t tint, float level);
/* Sorgente in coordinate schermo: raggio in pixel, colore, potenza (1 = porta a piena luce al centro). */
ENG_API void light_add(lightmap *l, int x, int y, int radius, uint32_t rgb, float power);
/* Variazione a grande scala ancorata al mondo (macchie d'ombra, terreno sporco): spezza la ripetizione dei
 * riquadri. cam_x/cam_y: camera in pixel del mondo; strength 0..1; scale: dimensione delle macchie in pixel. */
ENG_API void light_grime(lightmap *l, int cam_x, int cam_y, float strength, int scale);
/* Moltiplica i pixel per la luce interpolata, smorza i colori e applica vignettatura e lampo. */
ENG_API void light_apply(const lightmap *l, gfx_image *dst);

/* Tempo atmosferico come lo manda il server: 0 sereno, 1 nuvole, 2 nebbia, 3 pioggia, 4 neve, 5 temporale. */
enum { LWX_CLEAR = 0, LWX_CLOUDS, LWX_FOG, LWX_RAIN, LWX_SNOW, LWX_STORM };
/* Luce ambiente per ora (0-23), tempo e interno/esterno: tinta e livello. */
ENG_API void light_ambient(int hour, int weather, int indoor, uint32_t *tint, float *level);
/* Particelle e nebbia (prima di light_apply, cosi' ne prendono la luce). t in millisecondi, la camera fa
 * scorrere le gocce insieme al mondo. Ritorna l'intensita' del lampo da mettere in l->flash (0 se nessuno). */
ENG_API float weather_draw(gfx_image *dst, int weather, uint64_t t_ms, int cam_x, int cam_y);

#ifdef __cplusplus
}
#endif
#endif
