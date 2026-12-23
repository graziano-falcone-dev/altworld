/* test_crypt.c - hash delle password portabile (sha512crypt.c): vettori noti della specifica e, dove c'e' libcrypt,
 * confronto con quella: un database creato su Linux deve valere anche su Windows e viceversa. uso: test_crypt */
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <crypt.h>
#endif
#include "../common/auth.h"
#include "../common/sha512crypt.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

int main(void)
{
    static const struct { const char *set, *key, *want; } V[] = {
        { "$6$saltstring", "Hello world!",
          "$6$saltstring$svn8UoSVapNtMuq1ukKS4tPQd8iKwSMHWjl/O817G3uBnIFNjnQJuesI68u4OTLiBFdcbYEdFCoEOfaS35inz1" },
        { "$6$rounds=10000$saltstringsaltstring", "Hello world!",
          "$6$rounds=10000$saltstringsaltst$OW1/O6BYHV6BcXZu8QVeXbDWra3Oeqh0sbHbbMCVNSnCM/UrjmM0Dp8vOuZeHBy/YTBmSK6H9qs/y3RnOaw5v." },
        { "$6$rounds=10$roundstoolow", "the minimum number is still observed",
          "$6$rounds=1000$roundstoolow$kUMsbe306n21p9R.FRkW3IGn.S9NPN0x50YhH1xhLsPuWGsUSklZt58jaTfF4ZEQpyUNGc0dqbpBYYBaHHrsX." },
    };
    char h[256];
    for (size_t i = 0; i < sizeof V / sizeof V[0]; i++)
        CHECK(sha512_crypt(V[i].key, V[i].set, h, sizeof h) == 0 && !strcmp(h, V[i].want), "vettore della specifica");
    CHECK(sha512_crypt("x", "$5$abc", h, sizeof h) != 0 && sha512_crypt("x", "$6$abc", h, 20) != 0, "formato o spazio non validi");

#ifndef _WIN32
    /* tutte le lunghezze attorno ai confini dei blocchi (chiavi della macchina comprese: 64) */
    static const char *const SALT[] = { "$6$rounds=1000$a$", "$6$rounds=1003$abcdefgh$", "$6$rounds=1000$0123456789abcdef$" };
    char key[160];
    int diff = 0;
    for (int l = 0; l < 140; l++) {
        for (int k = 0; k < l; k++) key[k] = (char)(33 + (k * 7 + l) % 94);
        key[l] = 0;
        struct crypt_data cd;
        memset(&cd, 0, sizeof cd);
        const char *r = crypt_r(key, SALT[l % 3], &cd);
        if (!r || sha512_crypt(key, SALT[l % 3], h, sizeof h) != 0 || strcmp(r, h) != 0) diff++;
    }
    CHECK(diff == 0, "uguale a libcrypt per 140 lunghezze");
#endif

    CHECK(auth_hash_password("segreta-123", h, sizeof h) == 0 && auth_verify("segreta-123", h) &&
          !auth_verify("segreta-124", h), "creazione e verifica");
    CHECK(auth_verify("Hello world!", V[0].want), "verifica di un hash gia' nel database");
    if (!fails) printf("test_crypt: OK\n");
    return fails != 0;
}
