#define _POSIX_C_SOURCE 200809L
#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

int cfg_set(config *c, const char *key, const char *val)
{
    for (int i = 0; i < c->n; i++)
        if (strcmp(c->item[i].key, key) == 0) {
            snprintf(c->item[i].val, sizeof c->item[i].val, "%s", val);
            return 0;
        }
    if (c->n >= CFG_MAX) return -1;
    snprintf(c->item[c->n].key, sizeof c->item[c->n].key, "%s", key);
    snprintf(c->item[c->n].val, sizeof c->item[c->n].val, "%s", val);
    c->n++;
    return 0;
}

int cfg_load(config *c, const char *path)
{
    size_t sz;
    uint8_t *txt = plat_file_read(path, &sz);
    if (!txt) return -1;
    char *save, *line = strtok_r((char *)txt, "\n", &save);
    for (; line; line = strtok_r(NULL, "\n", &save)) {
        line = trim(line);
        if (!*line || *line == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        cfg_set(c, trim(line), trim(eq + 1));
    }
    plat_free(txt);
    return 0;
}

int cfg_save(const config *c, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    for (int i = 0; i < c->n; i++) fprintf(f, "%s=%s\n", c->item[i].key, c->item[i].val);
    return fclose(f) == 0 ? 0 : -1;
}

const char *cfg_get(const config *c, const char *key, const char *def)
{
    for (int i = 0; i < c->n; i++)
        if (strcmp(c->item[i].key, key) == 0) return c->item[i].val;
    return def;
}

int cfg_get_int(const config *c, const char *key, int def)
{
    const char *v = cfg_get(c, key, NULL);
    return v ? atoi(v) : def;
}
