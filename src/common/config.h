/* config.h - file di configurazione chiave=valore (un file unico per installazione). */
#ifndef ALTW_CONFIG_H
#define ALTW_CONFIG_H

#include <stddef.h>
#include "../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CFG_MAX 128

typedef struct {
    char key[48];
    char val[160];
} cfg_item;

typedef struct {
    cfg_item item[CFG_MAX];
    int      n;
} config;

/* Righe "chiave=valore", '#' commenti. Ritorna 0 ok, -1 se il file non esiste. */
PLAT_API int         cfg_load(config *c, const char *path);
PLAT_API int         cfg_save(const config *c, const char *path);
PLAT_API const char *cfg_get(const config *c, const char *key, const char *def);
PLAT_API int         cfg_get_int(const config *c, const char *key, int def);
PLAT_API int         cfg_set(config *c, const char *key, const char *val);

#ifdef __cplusplus
}
#endif
#endif
