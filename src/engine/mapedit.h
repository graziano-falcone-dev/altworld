/* mapedit.h - operazioni dell'editor mappe, riusabili anche in gioco (arredo, giardino). */
#ifndef ALTW_MAPEDIT_H
#define ALTW_MAPEDIT_H

#include "map.h"

#ifdef __cplusplus
extern "C" {
#endif

ENG_API void map_init(altmap *m, int tile, const char *tileset);
ENG_API int  map_set_tile(altmap *m, int layer, int x, int y, int id);   /* 0 ok, -1 fuori limiti */
/* Salva la mappa (mx,my) come file del mondo e la rende subito visibile a world_map. */
ENG_API int  world_save_map(altworld *w, int mx, int my, const altmap *m);
/* Nuova mappa come estensione: copia i bordi dalle mappe adiacenti esistenti.
 * Ordine: prima alto/basso, poi sinistra/destra (a sinistra/destra vince negli angoli).
 * Ritorna il numero di vicini trovati. */
ENG_API int  map_extend(altworld *w, int mx, int my, altmap *out, int tile, const char *tileset);

#ifdef __cplusplus
}
#endif
#endif
