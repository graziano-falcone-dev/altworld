/* input.h - azioni di gioco e rebind a tre categorie di dispositivo. */
#ifndef ALTW_INPUT_H
#define ALTW_INPUT_H

#include "engine.h"
#include "../common/config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Movimento, azione, menu e scorciatoie dei pannelli (borsa, equipaggiamento, lavora, compagni, proprieta'). */
typedef enum { ACT_UP = 0, ACT_DOWN, ACT_RIGHT, ACT_LEFT, ACT_ACTION, ACT_MENU,
               ACT_BAG, ACT_EQUIP, ACT_WORK, ACT_PARTY, ACT_PROPS,
               ACT_BELT1, ACT_BELT2, ACT_BELT3, ACT_BELT4,       /* cintura: cibo e pozioni a portata di mano */
               ACT_RUN,                                          /* tenuto premuto: corsa (consuma stamina) */
               ACT_COUNT } input_action;
typedef enum { DEV_KEYBOARD = 0, DEV_MOUSE, DEV_JOYPAD, DEV_COUNT } input_device;

#define INPUT_BINDINGS 4

typedef struct {
    int code[ACT_COUNT][DEV_COUNT][INPUT_BINDINGS];   /* 0 = vuoto */
} input_map;

/* Default: frecce o WASD, Z / click sx = azione, X / click dx = menu. */
ENG_API void input_defaults(input_map *m);
/* Legge le chiavi key.<azione>, mouse.<azione>, pad.<azione> (liste separate da virgola). */
ENG_API void input_load(input_map *m, const config *c);
ENG_API void input_store(const input_map *m, config *c);
ENG_API void input_rebind(input_map *m, input_action a, input_device d, int slot, int code);
/* Azione associata a un tasto/pulsante, -1 se nessuna. */
ENG_API int  input_lookup(const input_map *m, input_device d, int code);

ENG_API int         input_key_from_name(const char *name);
ENG_API const char *input_key_name(int code, char *buf, size_t n);
ENG_API const char *input_action_name(input_action a);
/* Nome in italiano per i menu. */
ENG_API const char *input_action_label(input_action a);
/* Primo tasto associato all'azione, scritto in buf ("" se nessuno). */
ENG_API const char *input_first_key(const input_map *m, input_action a, char *buf, size_t n);

#ifdef __cplusplus
}
#endif
#endif
