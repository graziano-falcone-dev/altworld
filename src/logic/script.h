/* script.h - scripting gf_basic: INCLUDE, SUB ON_<TRIGGER>_<nome>, funzioni del motore. */
#ifndef ALTW_SCRIPT_H
#define ALTW_SCRIPT_H

#include "logic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct script script;

/* Crea l'interprete e collega il gestore eventi del mondo logico. */
LG_API script *script_create(lworld *lw);
LG_API void    script_destroy(script *s);
/* Carica il file globale espandendo INCLUDE "file" (relativo al file che lo cita).
 * Ritorna 0 se ok, -1 se errore (vedi script_error). */
LG_API int     script_load(script *s, const char *path);
/* Esegue la subroutine (case-insensitive). Ritorna 0 ok, 1 se la subroutine non esiste, -1 errore. */
LG_API int     script_call(script *s, const char *sub, int actor);
LG_API int     script_has_sub(const script *s, const char *sub);
LG_API const char *script_error(const script *s);
/* Gestore di GIVE(item$, qty): chiamato con l'oggetto-attore che ha causato l'evento. */
typedef void (*script_give_fn)(void *ctx, int actor, const char *item, long qty);
LG_API void    script_set_give_handler(script *s, script_give_fn fn, void *ctx);
/* Registro testuale prodotto da LOG/ANIMATION (una riga per chiamata), per test e debug. */
LG_API const char *script_log(const script *s);
LG_API void        script_log_clear(script *s);

#ifdef __cplusplus
}
#endif
#endif
