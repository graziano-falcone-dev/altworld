#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int floordiv(int a, int b) { int q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; }

int map_save(const altmap *m, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "ALTMAP 1\ntile %d\ntileset %s\n", m->tile, m->tileset_name);
    for (int l = 0; l < MAP_LAYERS; l++) {
        fprintf(f, "layer %d\n", l);
        for (int y = 0; y < MAP_H; y++) {
            for (int x = 0; x < MAP_W; x++) fprintf(f, x ? " %d" : "%d", m->t[l][y][x]);
            fputc('\n', f);
        }
    }
    return fclose(f) == 0 ? 0 : -1;
}

/* Parser tollerante: ritorna 0 se ok. Il tileset viene risolto dal chiamante. */
static int map_parse(altmap *m, const char *text)
{
    const char *p = text;
    char word[64];
    int n, layer = -1;
    if (sscanf(p, "ALTMAP %d%n", &n, &(int){0}) != 1 || n != 1) return -1;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[512];
        if (len >= sizeof line) return -1;
        memcpy(line, p, len); line[len] = 0;
        p += len + (eol ? 1 : 0);
        if (sscanf(line, "tile %d", &n) == 1) { if (n < 4 || n > 256) return -1; m->tile = n; }
        else if (sscanf(line, "tileset %63s", word) == 1) strcpy(m->tileset_name, word);
        else if (sscanf(line, "layer %d", &n) == 1) {
            if (n < 0 || n >= MAP_LAYERS) return -1;
            layer = n;
            for (int y = 0; y < MAP_H; y++) {
                const char *e2 = strchr(p, '\n');
                size_t l2 = e2 ? (size_t)(e2 - p) : strlen(p);
                if (l2 == 0 && !e2) return -1;
                char *end;
                const char *q = p;
                for (int x = 0; x < MAP_W; x++) {
                    long v = strtol(q, &end, 10);
                    if (end == q || v < 0 || v > 65535) return -1;
                    m->t[layer][y][x] = (uint16_t)v;
                    q = end;
                }
                p += l2 + (e2 ? 1 : 0);
            }
        }
    }
    return layer >= 0 && m->tileset_name[0] ? 0 : -1;
}

altworld *world_open(const char *dir, int w_maps, int h_maps, int tile)
{
    if (w_maps < 1 || h_maps < 1 || w_maps > WORLD_MAX || h_maps > WORLD_MAX) return NULL;
    altworld *w = plat_calloc(sizeof *w);
    if (!w) return NULL;
    snprintf(w->dir, sizeof w->dir, "%s", dir);
    if (tile <= 0) {
        tile = 32;
        for (int i = 0; i < w_maps * h_maps && tile == 32; i++) {
            char path[320], line[64];
            int n;
            snprintf(path, sizeof path, "%s/map_%d_%d.map", dir, i % w_maps, i / w_maps);
            FILE *f = fopen(path, "r");
            if (!f) continue;
            for (int l = 0; l < 4 && fgets(line, sizeof line, f); l++)
                if (sscanf(line, "tile %d", &n) == 1 && n >= 4 && n <= 256) { tile = n; break; }
            fclose(f);
        }
    }
    w->w = w_maps; w->h = h_maps; w->tile = tile;
    return w;
}

static void unload(altworld *w, int idx)
{
    plat_free(w->maps[idx]);
    w->maps[idx] = NULL;
}

void world_close(altworld *w)
{
    if (!w) return;
    for (int i = 0; i < WORLD_MAX * WORLD_MAX; i++) unload(w, i);
    for (int i = 0; i < w->ts_count; i++) gfx_destroy(w->ts_img[i]);
    plat_free(w);
}

static gfx_image *tileset_get(altworld *w, const char *name)
{
    for (int i = 0; i < w->ts_count; i++)
        if (strcmp(w->ts_name[i], name) == 0) return w->ts_img[i];
    if (w->ts_count >= WORLD_TILESETS) return NULL;
    char path[320];
    snprintf(path, sizeof path, "%s/%s", w->dir, name);
    gfx_image *img = gfx_load_bmp(path);
    if (!img) return NULL;
    snprintf(w->ts_name[w->ts_count], 64, "%s", name);
    w->ts_img[w->ts_count++] = img;
    return img;
}

altmap *world_map(altworld *w, int mx, int my)
{
    if (mx < 0 || my < 0 || mx >= w->w || my >= w->h) return NULL;
    int idx = my * WORLD_MAX + mx;
    if (w->maps[idx]) return w->maps[idx];
    if (w->missing[idx]) return NULL;

    char path[320];
    snprintf(path, sizeof path, "%s/map_%d_%d.map", w->dir, mx, my);
    size_t sz;
    uint8_t *txt = plat_file_read(path, &sz);
    altmap *m = NULL;
    if (txt) {
        m = plat_calloc(sizeof *m);
        if (m && map_parse(m, (const char *)txt) == 0) {
            m->tileset = tileset_get(w, m->tileset_name);
            if (m->tileset) m->tileset_cols = m->tileset->w / m->tile;
        }
        if (m && (!m->tileset || m->tileset_cols < 1)) { plat_free(m); m = NULL; }
        plat_free(txt);
    }
    if (!m) { w->missing[idx] = 1; return NULL; }
    w->maps[idx] = m;
    return m;
}

void world_stream(altworld *w, int mx, int my)
{
    for (int y = 0; y < w->h; y++)
        for (int x = 0; x < w->w; x++) {
            int near = (x >= mx - 1 && x <= mx + 1 && y >= my - 1 && y <= my + 1);
            if (near) world_map(w, x, y);
            else if (w->maps[y * WORLD_MAX + x]) unload(w, y * WORLD_MAX + x);
        }
}

int world_has_tile(altworld *w, int gx, int gy)
{
    return world_map(w, floordiv(gx, MAP_W), floordiv(gy, MAP_H)) != NULL;
}

int world_tile(altworld *w, int layer, int gx, int gy)
{
    altmap *m = world_map(w, floordiv(gx, MAP_W), floordiv(gy, MAP_H));
    if (!m || layer < 0 || layer >= MAP_LAYERS) return 0;
    return m->t[layer][gy - floordiv(gy, MAP_H) * MAP_H][gx - floordiv(gx, MAP_W) * MAP_W];
}
