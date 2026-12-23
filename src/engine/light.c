#include "light.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int light_init(lightmap *l, int scr_w, int scr_h, int cell, float vignette)
{
    memset(l, 0, sizeof *l);
    l->sw = scr_w; l->sh = scr_h; l->cell = cell > 0 ? cell : 4;
    l->gw = scr_w / l->cell + 2; l->gh = scr_h / l->cell + 2;
    size_t n = (size_t)l->gw * (size_t)l->gh;
    l->r = malloc(n * sizeof *l->r);
    l->g = malloc(n * sizeof *l->g);
    l->b = malloc(n * sizeof *l->b);
    l->vig = malloc((size_t)scr_w * (size_t)scr_h * sizeof *l->vig);
    if (!l->r || !l->g || !l->b || !l->vig) { light_free(l); return -1; }
    float cx = scr_w / 2.0f, cy = scr_h / 2.0f, rr = cx * cx + cy * cy;
    for (int y = 0; y < scr_h; y++)
        for (int x = 0; x < scr_w; x++) {
            float dx = x - cx, dy = (y - cy) * 1.15f;
            float d = (dx * dx + dy * dy) / rr;              /* 0 al centro, ~1 agli angoli */
            l->vig[y * scr_w + x] = 1.0f - vignette * d * d * 1.3f;
        }
    l->desat = 0.22f;
    return 0;
}

void light_free(lightmap *l)
{
    free(l->r); free(l->g); free(l->b); free(l->vig);
    memset(l, 0, sizeof *l);
}

void light_begin(lightmap *l, uint32_t tint, float level)
{
    float r = ((tint >> 16) & 255) / 255.0f * level, g = ((tint >> 8) & 255) / 255.0f * level,
          b = (tint & 255) / 255.0f * level;
    size_t n = (size_t)l->gw * (size_t)l->gh;
    for (size_t i = 0; i < n; i++) { l->r[i] = r; l->g[i] = g; l->b[i] = b; }
    l->flash = 0;
}

static float ghash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}

static float gnoise(float x, float y)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = ghash(xi, yi), b = ghash(xi + 1, yi), c = ghash(xi, yi + 1), d = ghash(xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

void light_grime(lightmap *l, int cam_x, int cam_y, float strength, int scale)
{
    if (strength <= 0 || scale <= 0) return;
    float inv = 1.0f / (float)scale;
    for (int j = 0; j < l->gh; j++)
        for (int i = 0; i < l->gw; i++) {
            float wx = (float)(cam_x + i * l->cell) * inv, wy = (float)(cam_y + j * l->cell) * inv;
            float n = 0.65f * gnoise(wx, wy) + 0.35f * gnoise(wx * 2.7f + 17.0f, wy * 2.7f + 5.0f);   /* 0..1 */
            float k = 1.0f - strength * n * n;
            size_t q = (size_t)j * (size_t)l->gw + (size_t)i;
            l->r[q] *= k; l->g[q] *= k; l->b[q] *= k * 1.02f;
        }
}

void light_add(lightmap *l, int x, int y, int radius, uint32_t rgb, float power)
{
    if (radius <= 0 || power <= 0) return;
    float cr = ((rgb >> 16) & 255) / 255.0f * power, cg = ((rgb >> 8) & 255) / 255.0f * power,
          cb = (rgb & 255) / 255.0f * power;
    int c = l->cell;
    int x0 = (x - radius) / c - 1, x1 = (x + radius) / c + 1, y0 = (y - radius) / c - 1, y1 = (y + radius) / c + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= l->gw) x1 = l->gw - 1;
    if (y1 >= l->gh) y1 = l->gh - 1;
    float inv = 1.0f / ((float)radius * (float)radius);
    for (int gy = y0; gy <= y1; gy++)
        for (int gx = x0; gx <= x1; gx++) {
            float dx = (float)(gx * c - x), dy = (float)(gy * c - y) * 1.2f;   /* un po' schiacciata: vista dall'alto */
            float d = (dx * dx + dy * dy) * inv;
            if (d >= 1.0f) continue;
            float f = (1.0f - d) * (1.0f - d);
            size_t i = (size_t)gy * (size_t)l->gw + (size_t)gx;
            l->r[i] += cr * f; l->g[i] += cg * f; l->b[i] += cb * f;
        }
}

static inline int clamp255(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }

void light_apply(const lightmap *l, gfx_image *dst)
{
    int w = dst->w < l->sw ? dst->w : l->sw, h = dst->h < l->sh ? dst->h : l->sh, c = l->cell;
    float invc = 1.0f / (float)c, fl = l->flash * 255.0f, ds = l->desat;
    for (int y = 0; y < h; y++) {
        int gy = y / c;
        float ty = (float)(y - gy * c) * invc;
        const float *r0 = l->r + (size_t)gy * l->gw, *r1 = r0 + l->gw;
        const float *g0 = l->g + (size_t)gy * l->gw, *g1 = g0 + l->gw;
        const float *b0 = l->b + (size_t)gy * l->gw, *b1 = b0 + l->gw;
        uint32_t *row = dst->px + (size_t)y * dst->w;
        const float *vg = l->vig + (size_t)y * l->sw;
        for (int x = 0; x < w; x++) {
            int gx = x / c;
            float tx = (float)(x - gx * c) * invc;
            float w00 = (1 - tx) * (1 - ty), w10 = tx * (1 - ty), w01 = (1 - tx) * ty, w11 = tx * ty;
            float lr = r0[gx] * w00 + r0[gx + 1] * w10 + r1[gx] * w01 + r1[gx + 1] * w11;
            float lg = g0[gx] * w00 + g0[gx + 1] * w10 + g1[gx] * w01 + g1[gx + 1] * w11;
            float lb = b0[gx] * w00 + b0[gx + 1] * w10 + b1[gx] * w01 + b1[gx + 1] * w11;
            /* oltre la piena luce si satura dolcemente (bagliore senza bruciare) */
            if (lr > 1.0f) lr = 1.0f + (lr - 1.0f) * 0.35f;
            if (lg > 1.0f) lg = 1.0f + (lg - 1.0f) * 0.35f;
            if (lb > 1.0f) lb = 1.0f + (lb - 1.0f) * 0.35f;
            uint32_t p = row[x];
            float pr = (float)((p >> 16) & 255), pg = (float)((p >> 8) & 255), pb = (float)(p & 255);
            float lum = pr * 0.30f + pg * 0.59f + pb * 0.11f;
            pr += (lum - pr) * ds; pg += (lum - pg) * ds; pb += (lum - pb) * ds;
            float v = vg[x];
            row[x] = (p & 0xFF000000u) | (uint32_t)clamp255(pr * lr * v + fl) << 16 |
                     (uint32_t)clamp255(pg * lg * v + fl) << 8 | (uint32_t)clamp255(pb * lb * v + fl);
        }
    }
}

void light_ambient(int hour, int weather, int indoor, uint32_t *tint, float *level)
{
    if (indoor) { *tint = 0xFFD8B0; *level = 0.34f; return; }   /* interni: penombra calda, la fanno le candele */
    /* livello e tinta per ora: notte blu, alba rosata, giorno neutro, tramonto arancio */
    static const struct { float lv; uint32_t t; } H[24] = {
        { 0.20f, 0x7088D0 }, { 0.20f, 0x7088D0 }, { 0.20f, 0x7088D0 }, { 0.20f, 0x7088D0 }, { 0.24f, 0x8090D0 },
        { 0.40f, 0xD0A0B0 }, { 0.62f, 0xF0C0A0 }, { 0.80f, 0xFFE8D0 }, { 0.90f, 0xFFF4E8 }, { 0.95f, 0xFFFFF8 },
        { 0.98f, 0xFFFFFF }, { 1.00f, 0xFFFFFF }, { 1.00f, 0xFFFFFF }, { 1.00f, 0xFFFFFF }, { 0.98f, 0xFFFFF8 },
        { 0.95f, 0xFFF8EC }, { 0.90f, 0xFFF0D8 }, { 0.80f, 0xFFD8B0 }, { 0.64f, 0xF0B080 }, { 0.46f, 0xC090A0 },
        { 0.32f, 0x8C90C8 }, { 0.24f, 0x7890D0 }, { 0.20f, 0x7088D0 }, { 0.20f, 0x7088D0 },
    };
    if (hour < 0 || hour > 23) hour = 12;
    float lv = H[hour].lv;
    uint32_t t = H[hour].t;
    switch (weather) {
    case LWX_CLOUDS: lv *= 0.85f; break;
    case LWX_FOG:    lv *= 0.80f; break;
    case LWX_RAIN:   lv *= 0.68f; t = 0xC8D0E0; break;
    case LWX_SNOW:   lv *= 0.92f; t = 0xE0E8FF; break;
    case LWX_STORM:  lv *= 0.50f; t = 0xA8B0D0; break;
    default: break;
    }
    if (weather == LWX_RAIN || weather == LWX_STORM || weather == LWX_SNOW) {   /* tinta del tempo mescolata all'ora */
        uint32_t h = H[hour].t;
        t = (((((h >> 16) & 255) + ((t >> 16) & 255)) / 2) << 16) | (((((h >> 8) & 255) + ((t >> 8) & 255)) / 2) << 8) |
            (((h & 255) + (t & 255)) / 2);
    }
    *tint = t;
    *level = lv;
}

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

/* Mescola rgb sul pixel con opacita' a (0..256). */
static inline void blend(gfx_image *d, int x, int y, uint32_t rgb, int a)
{
    if (x < 0 || y < 0 || x >= d->w || y >= d->h) return;
    uint32_t *p = &d->px[(size_t)y * d->w + x], q = *p;
    int r = (int)((q >> 16) & 255), g = (int)((q >> 8) & 255), b = (int)(q & 255);
    r += (((int)((rgb >> 16) & 255) - r) * a) >> 8;
    g += (((int)((rgb >> 8) & 255) - g) * a) >> 8;
    b += (((int)(rgb & 255) - b) * a) >> 8;
    *p = (q & 0xFF000000u) | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

/* Rumore di valore liscio e periodico (per la nebbia). */
static float vnoise(float x, float y, uint32_t seed)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float v[4];
    for (int k = 0; k < 4; k++)
        v[k] = (hash32((uint32_t)(xi + (k & 1)) * 73856093u ^ (uint32_t)(yi + (k >> 1)) * 19349663u ^ seed) & 0xFFFF) / 65535.0f;
    return (v[0] * (1 - fx) + v[1] * fx) * (1 - fy) + (v[2] * (1 - fx) + v[3] * fx) * fy;
}

float weather_draw(gfx_image *dst, int weather, uint64_t t_ms, int cam_x, int cam_y)
{
    int W = dst->w, H = dst->h;
    float t = (float)(t_ms % 1000000) / 1000.0f;
    if (weather == LWX_RAIN || weather == LWX_STORM) {
        int n = (W * H) / (weather == LWX_STORM ? 900 : 1500);
        for (int i = 0; i < n; i++) {
            uint32_t h = hash32((uint32_t)i * 2654435761u);
            float speed = 520.0f + (h & 255) * 1.6f;                 /* pixel al secondo */
            int len = 7 + (int)((h >> 8) & 7);
            int bx = (int)((h >> 12) % (uint32_t)(W + 64)), by = (int)((h >> 3) % (uint32_t)(H + 64));
            int y = ((int)(by + t * speed) - cam_y) % (H + 64);
            int x = ((int)(bx + t * speed * 0.18f) - cam_x) % (W + 64);
            if (y < 0) y += H + 64;
            if (x < 0) x += W + 64;
            x -= 32; y -= 32;
            int a = 70 + (int)((h >> 20) & 63);
            for (int k = 0; k < len; k++) blend(dst, x + k / 5, y + k, 0xB8C8E0, a);
        }
        if (weather == LWX_STORM) {                                 /* un lampo ogni tanto: due bagliori ravvicinati */
            uint32_t slot = (uint32_t)(t_ms / 6000);
            if ((hash32(slot) & 3) == 0) {
                int ph = (int)(t_ms % 6000) - (int)(hash32(slot ^ 77) % 4000);
                if (ph >= 0 && ph < 90) return 0.55f;
                if (ph >= 160 && ph < 230) return 0.35f;
            }
        }
        return 0;
    }
    if (weather == LWX_SNOW) {
        int n = (W * H) / 1400;
        for (int i = 0; i < n; i++) {
            uint32_t h = hash32((uint32_t)i * 40503u + 17);
            float speed = 30.0f + (h & 63);
            int bx = (int)((h >> 8) % (uint32_t)(W + 32)), by = (int)((h >> 2) % (uint32_t)(H + 32));
            float sway = sinf(t * (0.8f + (h & 7) * 0.15f) + (float)(h & 1023)) * 10.0f;
            int y = ((int)(by + t * speed) - cam_y) % (H + 32);
            int x = ((int)(bx + sway) - cam_x) % (W + 32);
            if (y < 0) y += H + 32;
            if (x < 0) x += W + 32;
            x -= 16; y -= 16;
            int big = (h >> 28) & 1;
            blend(dst, x, y, 0xF4F8FF, 220);
            if (big) { blend(dst, x + 1, y, 0xF4F8FF, 160); blend(dst, x, y + 1, 0xF4F8FF, 160); blend(dst, x + 1, y + 1, 0xE0E8F0, 120); }
        }
        return 0;
    }
    if (weather == LWX_FOG || weather == LWX_CLOUDS) {
        /* banchi di nebbia che scorrono (con le nuvole solo ombre leggere) */
        float drift = t * 6.0f;
        int maxa = weather == LWX_FOG ? 150 : 50;
        uint32_t col = weather == LWX_FOG ? 0xB8BCC4 : 0x202830;
        for (int y = 0; y < H; y += 2)
            for (int x = 0; x < W; x += 2) {
                float wx = (x + cam_x + drift) / 140.0f, wy = (y + cam_y) / 110.0f;
                float v = vnoise(wx, wy, 11) * 0.65f + vnoise(wx * 2.3f, wy * 2.3f, 29) * 0.35f;
                v = (v - 0.3f) / 0.7f;
                if (v <= 0) continue;
                int a = (int)(v * maxa);
                blend(dst, x, y, col, a); blend(dst, x + 1, y, col, a);
                blend(dst, x, y + 1, col, a); blend(dst, x + 1, y + 1, col, a);
            }
    }
    return 0;
}
