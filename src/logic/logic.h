/* logic.h - griglia logica: slot, collisioni, trigger ed eventi. Nessuna grafica. */
#ifndef ALTW_LOGIC_H
#define ALTW_LOGIC_H

#include "../platform/platform.h"

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LG_API PLAT_EXPORT

#define LG_MAP_W   26
#define LG_MAP_H   26
#define LG_LAYERS  6
#define LG_SLOTS   9          /* sotto-slot per livello e per riquadro */
#define LG_WORLD_MAX 16
#define LG_NAME_MAX 48
#define LG_OVERFLOW_RADIUS 6

typedef enum { LG_DIR_UP = 0, LG_DIR_DOWN, LG_DIR_RIGHT, LG_DIR_LEFT } lg_dir;

/* Tipi di trigger/evento. Nome subroutine: ON_<TIPO>_<nome>. */
typedef enum {
    LG_EV_STEP = 0,    /* sovrapposizione: un oggetto entra nel riquadro        */
    LG_EV_TOUCH,       /* contatto: ci si scontra con un riquadro/oggetto bloccato */
    LG_EV_ACTION,      /* azione (Z / click) sul riquadro di fronte             */
    LG_EV_COUNT
} lg_event_kind;

typedef struct lworld lworld;

typedef struct {
    lg_event_kind kind;
    const char   *name;      /* nome del trigger (suffisso della subroutine) */
    int           actor;     /* id oggetto che ha causato l'evento           */
    int           gx, gy;    /* riquadro dell'evento                         */
} lg_event;

typedef void (*lg_event_fn)(void *ctx, const lg_event *ev);

LG_API lworld *lg_create(int w_maps, int h_maps);
LG_API void    lg_destroy(lworld *lw);
LG_API void    lg_set_event_handler(lworld *lw, lg_event_fn fn, void *ctx);

/* Collisioni statiche (dal database del server): maschera di livelli bloccati. */
LG_API void lg_set_block(lworld *lw, int gx, int gy, uint8_t layer_mask);
LG_API void lg_set_trigger(lworld *lw, int gx, int gy, lg_event_kind kind, const char *name);
LG_API int  lg_in_world(const lworld *lw, int gx, int gy);

/* Oggetti: occupano uno slot di un livello di un riquadro. */
LG_API int  lg_obj_create(lworld *lw, int layer, int blocking, const char *name);
LG_API void lg_obj_destroy(lworld *lw, int id);
/* Piazza nello slot libero del riquadro; se pieno trabocca nel riquadro libero piu' vicino.
 * Ritorna 0 e scrive la posizione effettiva in *ogx,*ogy (se non NULL), -1 se non c'e' posto. */
LG_API int  lg_obj_place(lworld *lw, int id, int gx, int gy, int *ogx, int *ogy);
LG_API void lg_obj_remove(lworld *lw, int id);
LG_API int  lg_obj_pos(const lworld *lw, int id, int *gx, int *gy);   /* -1 se non piazzato */
LG_API void lg_obj_set_blocking(lworld *lw, int id, int blocking);
LG_API int  lg_obj_blocking(const lworld *lw, int id);
LG_API int  lg_obj_layer(const lworld *lw, int id);
LG_API const char *lg_obj_name(const lworld *lw, int id);
LG_API int  lg_find_obj(const lworld *lw, const char *name);
LG_API int  lg_obj_max(const lworld *lw);                              /* id piu' alto in uso o libero (1..max) */
/* 1 se un oggetto con quel nome sta nel riquadro dell'oggetto `id` o in uno adiacente (4 direzioni). */
/* Primo oggetto piazzato nel riquadro (qualunque livello), 0 se nessuno. */
LG_API int  lg_first_obj_at(const lworld *lw, int gx, int gy);
LG_API int  lg_near_named(const lworld *lw, int id, const char *name);          /* primo id con quel nome, 0 se nessuno */

/* Occupazione e collisione. */
LG_API int  lg_slots_used(const lworld *lw, int gx, int gy, int layer);
LG_API int  lg_blocked(const lworld *lw, int gx, int gy, int layer);

/* Azioni dell'attore. Ritornano 1 se il passo e' avvenuto. Gli eventi passano dal gestore. */
LG_API int  lg_step(lworld *lw, int actor, lg_dir dir);
LG_API void lg_action(lworld *lw, int actor, lg_dir dir);
/* Teletrasporto: sposta senza controllare il percorso, poi scatta STEP dell'arrivo. */
LG_API int  lg_teleport(lworld *lw, int actor, int gx, int gy);

#ifdef __cplusplus
}
#endif
#endif
