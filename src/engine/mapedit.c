#include "mapedit.h"

#include <stdio.h>
#include <string.h>

void map_init(altmap *m, int tile, const char *tileset)
{
    memset(m, 0, sizeof *m);
    m->tile = tile;
    snprintf(m->tileset_name, sizeof m->tileset_name, "%s", tileset);
}

int map_set_tile(altmap *m, int layer, int x, int y, int id)
{
    if (layer < 0 || layer >= MAP_LAYERS || x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return -1;
    m->t[layer][y][x] = (uint16_t)id;
    return 0;
}

int world_save_map(altworld *w, int mx, int my, const altmap *m)
{
    if (mx < 0 || my < 0 || mx >= w->w || my >= w->h) return -1;
    char path[320];
    snprintf(path, sizeof path, "%s/map_%d_%d.map", w->dir, mx, my);
    if (map_save(m, path) != 0) return -1;
    int idx = my * WORLD_MAX + mx;
    plat_free(w->maps[idx]);
    w->maps[idx] = NULL;
    w->missing[idx] = 0;
    return 0;
}

int map_extend(altworld *w, int mx, int my, altmap *out, int tile, const char *tileset)
{
    map_init(out, tile, tileset);
    int found = 0;
    altmap *n;
    if ((n = world_map(w, mx, my - 1))) {            /* sopra: la mia riga 0 = la loro ultima */
        for (int l = 0; l < MAP_LAYERS; l++) memcpy(out->t[l][0], n->t[l][MAP_H - 1], sizeof out->t[l][0]);
        found++;
    }
    if ((n = world_map(w, mx, my + 1))) {            /* sotto: la mia ultima riga = la loro 0 */
        for (int l = 0; l < MAP_LAYERS; l++) memcpy(out->t[l][MAP_H - 1], n->t[l][0], sizeof out->t[l][0]);
        found++;
    }
    if ((n = world_map(w, mx - 1, my))) {            /* sinistra: colonna 0 = loro ultima colonna */
        for (int l = 0; l < MAP_LAYERS; l++)
            for (int y = 0; y < MAP_H; y++) out->t[l][y][0] = n->t[l][y][MAP_W - 1];
        found++;
    }
    if ((n = world_map(w, mx + 1, my))) {            /* destra */
        for (int l = 0; l < MAP_LAYERS; l++)
            for (int y = 0; y < MAP_H; y++) out->t[l][y][MAP_W - 1] = n->t[l][y][0];
        found++;
    }
    return found;
}
