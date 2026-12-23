/* keymenu.h - menu opzioni per il rebind dei tasti (tastiera e mouse; joypad predisposto).
 * Si naviga sempre con frecce, Invio ed Esc (fissi, cosi' il menu resta usabile qualunque sia il rebind). */
#ifndef ALTW_KEYMENU_H
#define ALTW_KEYMENU_H

#include "input.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Righe: le azioni, poi dispositivo, ripristino dei default, salva ed esci. */
enum { KM_ROW_DEVICE = ACT_COUNT, KM_ROW_DEFAULTS, KM_ROW_SAVE, KM_ROWS };

typedef struct {
    int          open;
    int          sel;        /* riga selezionata */
    int          waiting;    /* 1 = attende il nuovo tasto/pulsante per l'azione selezionata */
    int          saved;      /* 1 = l'utente ha scelto "salva": il chiamante scrive la configurazione */
    input_device dev;        /* dispositivo che si sta configurando */
    char         msg[48];
} keymenu;

ENG_API void keymenu_open(keymenu *k);
/* Applica un evento. Ritorna 1 se il menu l'ha consumato (il gioco lo deve ignorare). */
ENG_API int  keymenu_event(keymenu *k, input_map *m, const plat_event *ev);
ENG_API void keymenu_draw(const keymenu *k, const input_map *m, gfx_image *dst);

#ifdef __cplusplus
}
#endif
#endif
