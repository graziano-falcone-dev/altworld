/* auth.h - password, chiave della macchina, codici di reset. Indipendente dal trasporto. */
#ifndef ALTW_AUTH_H
#define ALTW_AUTH_H

#include <stddef.h>
#include "../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AUTH_HASH_MAX   128
#define AUTH_KEY_HEX    65        /* 32 byte in esadecimale + NUL */

/* Politica: nomi 3-24 [A-Za-z0-9_]; password 8-64 caratteri ASCII stampabili senza spazi;
 * e-mail locale@dominio con soli [A-Za-z0-9._%+-], max 80 caratteri. */
PLAT_API int auth_valid_username(const char *s);
PLAT_API int auth_valid_password(const char *s);
PLAT_API int auth_valid_email(const char *s);
PLAT_API int auth_valid_machine_key(const char *s);       /* 64 cifre esadecimali */

/* Hash salato (SHA-512 crypt con molti round) di una password o chiave; 0 ok. */
PLAT_API int auth_hash_password(const char *pw, char *out, size_t n);
PLAT_API int auth_hash_key(const char *key, char *out, size_t n);       /* meno round: la chiave ha alta entropia */
/* 1 se coincide. Tempo di confronto indipendente dal contenuto. */
PLAT_API int auth_verify(const char *secret, const char *hash);

/* Chiave locale della macchina: letta dal file, creata (32 byte casuali, permessi 0600) se manca. */
PLAT_API int auth_machine_key(const char *path, char out[AUTH_KEY_HEX]);
/* Codice numerico di 6 cifre per il reset. */
PLAT_API int auth_reset_code(char out[8]);

#ifdef __cplusplus
}
#endif
#endif
