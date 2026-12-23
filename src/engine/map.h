/* map.h - mappe a livelli e mondo a griglia di mappe. */
#ifndef ALTW_MAP_H
#define ALTW_MAP_H

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAP_W      26
#define MAP_H      26
#define MAP_LAYERS 6          /* livelli visivi 0-5 */
#define WORLD_MAX  16         /* lato massimo del mondo in mappe */
#define WORLD_TILESETS 8

typedef struct {
    int        tile;                         /* lato riquadro in pixel */
    char       tileset_name[64];
    gfx_image *tileset;                      /* condiviso, posseduto dal mondo */
    int        tileset_cols;
    uint16_t   t[MAP_LAYERS][MAP_H][MAP_W];  /* 0 = vuoto, n = indice n-1 nel tileset */
} altmap;

typedef struct {
    char       dir[240];
    int        w, h;                         /* dimensioni in mappe */
    int        tile;
    altmap    *maps[WORLD_MAX * WORLD_MAX];
    uint8_t    missing[WORLD_MAX * WORLD_MAX]; /* 1 = file assente (cache negativa) */
    char       ts_name[WORLD_TILESETS][64];
    gfx_image *ts_img[WORLD_TILESETS];
    int        ts_count;
} altworld;

/* Formato testo: "ALTMAP 1" / "tile N" / "tileset file.bmp" / "layer L" + 26 righe di 26 interi. */
ENG_API int  map_save(const altmap *m, const char *path);

/* tile <= 0: il lato del riquadro si legge dalla prima mappa esistente ("tile N"), altrimenti 32. */
ENG_API altworld *world_open(const char *dir, int w_maps, int h_maps, int tile);
ENG_API void      world_close(altworld *w);
/* Mappa (mx,my): carica a richiesta, NULL se fuori dal mondo o file assente. */
ENG_API altmap   *world_map(altworld *w, int mx, int my);
/* Carica la mappa (mx,my) e le 8 adiacenti, scarica le piu' lontane. */
ENG_API void      world_stream(altworld *w, int mx, int my);
/* Accesso per coordinate globali di riquadro. */
ENG_API int       world_has_tile(altworld *w, int gx, int gy);   /* esiste la mappa? */
ENG_API int       world_tile(altworld *w, int layer, int gx, int gy);

#ifdef __cplusplus
}
#endif
#endif
