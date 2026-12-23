#define _GNU_SOURCE
#include "auth.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32                                     /* MinGW non ha libcrypt: stessi hash dalla nostra versione */
#include "sha512crypt.h"
#else
#include <crypt.h>
#endif

/* Hash di secret con il sale (o l'hash completo) dato; 0 ok. */
static int crypt_to(const char *secret, const char *setting, char *out, size_t n)
{
#ifdef _WIN32
    return sha512_crypt(secret, setting, out, n);
#else
    struct crypt_data cd;
    memset(&cd, 0, sizeof cd);
    const char *r = crypt_r(secret, setting, &cd);
    if (!r || r[0] == '*' || strlen(r) >= n) return -1;
    strcpy(out, r);
    return 0;
#endif
}

int auth_valid_username(const char *s)
{
    size_t l = strlen(s);
    if (l < 3 || l > 24) return 0;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_') return 0;
    return 1;
}

int auth_valid_password(const char *s)
{
    size_t l = strlen(s);
    if (l < 8 || l > 64) return 0;
    for (; *s; s++) if ((unsigned char)*s <= 32 || (unsigned char)*s >= 127) return 0;
    return 1;
}

int auth_valid_email(const char *s)
{
    size_t l = strlen(s);
    const char *at = strchr(s, '@');
    if (l < 5 || l > 80 || !at || at == s || strchr(at + 1, '@') || !strchr(at + 1, '.')) return 0;
    for (const char *p = s; *p; p++)
        if (!isalnum((unsigned char)*p) && !strchr("._%+-@", *p)) return 0;
    if (at[1] == '.' || s[l - 1] == '.') return 0;
    return 1;
}

int auth_valid_machine_key(const char *s)
{
    if (strlen(s) != 64) return 0;
    for (; *s; s++) if (!isxdigit((unsigned char)*s)) return 0;
    return 1;
}

static int hash_with(const char *secret, unsigned rounds, char *out, size_t n)
{
    static const char B64[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    unsigned char raw[16];
    char salt[64];
    if (plat_random(raw, sizeof raw) != 0) return -1;
    char sv[17];
    for (int i = 0; i < 16; i++) sv[i] = B64[raw[i] & 63];
    sv[16] = 0;
    snprintf(salt, sizeof salt, "$6$rounds=%u$%s$", rounds, sv);
    return crypt_to(secret, salt, out, n);
}

int auth_hash_password(const char *pw, char *out, size_t n) { return hash_with(pw, 60000, out, n); }
int auth_hash_key(const char *key, char *out, size_t n)     { return hash_with(key, 5000, out, n); }

int auth_verify(const char *secret, const char *hash)
{
    char r[256];
    if (crypt_to(secret, hash, r, sizeof r) != 0) return 0;
    size_t a = strlen(r), b = strlen(hash);
    unsigned char diff = (unsigned char)(a != b);
    for (size_t i = 0; i < a && i < b; i++) diff |= (unsigned char)(r[i] ^ hash[i]);
    return diff == 0;
}

int auth_machine_key(const char *path, char out[AUTH_KEY_HEX])
{
    size_t sz;
    uint8_t *txt = plat_file_read(path, &sz);
    if (txt) {
        int ok = sz >= 64 && sz <= 66;
        if (ok) { memcpy(out, txt, 64); out[64] = 0; ok = auth_valid_machine_key(out); }
        plat_free(txt);
        if (ok) return 0;
        return -1;                               /* file presente ma non valido: non si sovrascrive */
    }
    unsigned char raw[32];
    if (plat_random(raw, sizeof raw) != 0) return -1;
    for (int i = 0; i < 32; i++) sprintf(out + i * 2, "%02x", raw[i]);
    FILE *f = plat_file_create_private(path);
    if (!f) return -1;
    int ok = fprintf(f, "%s\n", out) > 0;
    ok = (fclose(f) == 0) && ok;
    return ok ? 0 : -1;
}

int auth_reset_code(char out[8])
{
    unsigned char r[4];
    if (plat_random(r, sizeof r) != 0) return -1;
    unsigned v = ((unsigned)r[0] << 24 | (unsigned)r[1] << 16 | (unsigned)r[2] << 8 | r[3]) % 1000000u;
    snprintf(out, 8, "%06u", v);
    return 0;
}
