/* render.h - disegno del mondo a livelli con ordinamento degli sprite. */
#ifndef ALTW_RENDER_H
#define ALTW_RENDER_H

#include "actor.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Disegna il mondo con vista a (cam_x,cam_y) in pixel mondo.
 * Ordine: livelli 0-2, poi per ogni riga livello 3 e attori, infine livelli 4-5. */
ENG_API void render_world(gfx_image *dst, altworld *w, int cam_x, int cam_y,
                          const actor *const *actors, int n_actors,
                          int sprite_w, int sprite_h);

#ifdef __cplusplus
}
#endif
#endif
