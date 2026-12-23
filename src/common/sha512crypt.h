/* sha512crypt.h - crypt SHA-512 ("$6$...") dove il sistema non ha crypt_r (Windows). Stessi hash di libcrypt. */
#ifndef ALTW_SHA512CRYPT_H
#define ALTW_SHA512CRYPT_H

#include <stddef.h>
#include "../platform/platform.h"

#define SHA512CRYPT_MAX 128
/* setting: "$6$[rounds=N$]sale[$...]" (anche un hash completo, per la verifica). 0 ok, -1 formato non valido. */
PLAT_API int sha512_crypt(const char *key, const char *setting, char *out, size_t n);

#endif
