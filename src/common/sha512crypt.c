/* sha512crypt.c - SHA-512 (FIPS 180-4) e crypt "$6$" secondo la specifica pubblica di U. Drepper. */
#include "sha512crypt.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t h[8], len; unsigned char b[128]; size_t n; } sha;

static const uint64_t K[80] = {
    0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,0x3956c25bf348b538ULL,
    0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,0xd807aa98a3030242ULL,0x12835b0145706fbeULL,
    0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,
    0xc19bf174cf692694ULL,0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,0x983e5152ee66dfabULL,
    0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,
    0x06ca6351e003826fULL,0x142929670a0e6e70ULL,0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,
    0x53380d139d95b3dfULL,0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,0xd192e819d6ef5218ULL,
    0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,
    0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,
    0x682e6ff3d6b2b8a3ULL,0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,0xca273eceea26619cULL,
    0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,
    0x113f9804bef90daeULL,0x1b710b35131c471bULL,0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,
    0x431d67c49c100d4cULL,0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL };

#define ROR(x, n) ((x) >> (n) | (x) << (64 - (n)))

static void block(sha *s, const unsigned char *p)
{
    uint64_t w[80], v[8];
    for (int i = 0; i < 16; i++) {
        w[i] = 0;
        for (int j = 0; j < 8; j++) w[i] = w[i] << 8 | p[i * 8 + j];
    }
    for (int i = 16; i < 80; i++) {
        uint64_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (ROR(a, 1) ^ ROR(a, 8) ^ a >> 7) + w[i - 7] + (ROR(b, 19) ^ ROR(b, 61) ^ b >> 6);
    }
    memcpy(v, s->h, sizeof v);
    for (int i = 0; i < 80; i++) {
        uint64_t t1 = v[7] + (ROR(v[4], 14) ^ ROR(v[4], 18) ^ ROR(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint64_t t2 = (ROR(v[0], 28) ^ ROR(v[0], 34) ^ ROR(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]);
        v[4] += t1;
        v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
}

static void sha_init(sha *s)
{
    static const uint64_t H[8] = { 0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
                                   0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL };
    memcpy(s->h, H, sizeof H);
    s->len = 0; s->n = 0;
}

static void sha_add(sha *s, const void *data, size_t n)
{
    const unsigned char *p = data;
    s->len += n;
    while (n) {
        size_t k = 128 - s->n < n ? 128 - s->n : n;
        memcpy(s->b + s->n, p, k);
        s->n += k; p += k; n -= k;
        if (s->n == 128) { block(s, s->b); s->n = 0; }
    }
}

static void sha_end(sha *s, unsigned char out[64])
{
    uint64_t bits = s->len * 8;                    /* messaggi sotto 2^61 byte: la meta' alta e' zero */
    s->b[s->n++] = 0x80;
    if (s->n > 112) { memset(s->b + s->n, 0, 128 - s->n); block(s, s->b); s->n = 0; }
    memset(s->b + s->n, 0, 120 - s->n);
    for (int i = 0; i < 8; i++) s->b[120 + i] = (unsigned char)(bits >> (56 - 8 * i));
    block(s, s->b);
    for (int i = 0; i < 64; i++) out[i] = (unsigned char)(s->h[i / 8] >> (56 - 8 * (i % 8)));
}

/* aggiunge n byte ripetendo i 64 del digest */
static void add_rep(sha *s, const unsigned char d[64], size_t n)
{
    for (; n > 64; n -= 64) sha_add(s, d, 64);
    sha_add(s, d, n);
}

int sha512_crypt(const char *key, const char *setting, char *out, size_t n)
{
    static const char B64[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    if (strncmp(setting, "$6$", 3) != 0) return -1;
    const char *salt = setting + 3;
    unsigned long rounds = 5000;
    int custom = 0;
    if (strncmp(salt, "rounds=", 7) == 0) {
        char *end;
        rounds = strtoul(salt + 7, &end, 10);
        if (end == salt + 7 || *end != '$') return -1;
        salt = end + 1;
        if (rounds < 1000) rounds = 1000;
        if (rounds > 999999999UL) rounds = 999999999UL;
        custom = 1;
    }
    size_t sl = strcspn(salt, "$"), kl = strlen(key);
    if (sl > 16) sl = 16;
    if (kl > 256) return -1;                       /* qui bastano: password 64, chiave 64 */

    unsigned char a[64], b[64], dp[64], ds[64], pb[256], sb[16];
    sha s;
    sha_init(&s); sha_add(&s, key, kl); sha_add(&s, salt, sl); sha_add(&s, key, kl); sha_end(&s, b);
    sha_init(&s); sha_add(&s, key, kl); sha_add(&s, salt, sl); add_rep(&s, b, kl);
    for (size_t c = kl; c > 0; c >>= 1) {
        if (c & 1) sha_add(&s, b, 64);
        else sha_add(&s, key, kl);
    }
    sha_end(&s, a);
    sha_init(&s); for (size_t i = 0; i < kl; i++) sha_add(&s, key, kl);
    sha_end(&s, dp);
    sha_init(&s); for (int i = 0; i < 16 + a[0]; i++) sha_add(&s, salt, sl);
    sha_end(&s, ds);
    for (size_t i = 0; i < kl; i++) pb[i] = dp[i % 64];
    memcpy(sb, ds, sl);
    for (unsigned long r = 0; r < rounds; r++) {
        sha_init(&s);
        if (r & 1) sha_add(&s, pb, kl); else sha_add(&s, a, 64);
        if (r % 3) sha_add(&s, sb, sl);
        if (r % 7) sha_add(&s, pb, kl);
        if (r & 1) sha_add(&s, a, 64); else sha_add(&s, pb, kl);
        sha_end(&s, a);
    }

    char res[SHA512CRYPT_MAX];
    int o = custom ? snprintf(res, sizeof res, "$6$rounds=%lu$%.*s$", rounds, (int)sl, salt)
                   : snprintf(res, sizeof res, "$6$%.*s$", (int)sl, salt);
    /* terne di byte nell'ordine della specifica: (0,21,42), (22,43,1), (44,2,23)... e in coda il byte 63 */
    int x = 0, y = 21, z = 42;
    for (int i = 0; i < 21; i++) {
        unsigned v = (unsigned)a[x] << 16 | (unsigned)a[y] << 8 | a[z];
        for (int k = 0; k < 4; k++, v >>= 6) res[o++] = B64[v & 63];
        int nx = y + 1, ny = z + 1, nz = x + 1;
        x = nx; y = ny; z = nz;
    }
    res[o++] = B64[a[63] & 63]; res[o++] = B64[a[63] >> 6];
    res[o] = 0;
    if ((size_t)o >= n) return -1;
    memcpy(out, res, (size_t)o + 1);
    return 0;
}
