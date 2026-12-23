#define _POSIX_C_SOURCE 200809L
#include "input.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const char *ACT_NAME[ACT_COUNT] = { "up", "down", "right", "left", "action", "menu",
                                           "bag", "equip", "work", "party", "property",
                                           "belt1", "belt2", "belt3", "belt4", "run" };
static const char *ACT_LABEL[ACT_COUNT] = { "su", "giu'", "destra", "sinistra", "azione", "menu",
                                            "borsa", "equipaggiamento", "lavora", "compagni", "proprieta'",
                                            "cintura 1", "cintura 2", "cintura 3", "cintura 4", "corri" };
static const char *DEV_PREFIX[DEV_COUNT] = { "key", "mouse", "pad" };

static const struct { const char *name; int code; } KEYS[] = {
    { "Up", PLAT_KEY_UP }, { "Down", PLAT_KEY_DOWN }, { "Left", PLAT_KEY_LEFT },
    { "Right", PLAT_KEY_RIGHT }, { "Esc", PLAT_KEY_ESC }, { "Return", PLAT_KEY_RETURN },
    { "Space", PLAT_KEY_SPACE }, { "BackSpace", PLAT_KEY_BACKSPACE }, { "Shift", PLAT_KEY_SHIFT },
    { "ShiftR", PLAT_KEY_SHIFT_R },
};

const char *input_action_name(input_action a) { return a >= 0 && a < ACT_COUNT ? ACT_NAME[a] : ""; }
const char *input_action_label(input_action a) { return a >= 0 && a < ACT_COUNT ? ACT_LABEL[a] : ""; }

const char *input_first_key(const input_map *m, input_action a, char *buf, size_t n)
{
    buf[0] = 0;
    if (a < 0 || a >= ACT_COUNT) return buf;
    for (int s = 0; s < INPUT_BINDINGS; s++)
        if (m->code[a][DEV_KEYBOARD][s]) {
            input_key_name(m->code[a][DEV_KEYBOARD][s], buf, n);
            if (buf[0] && !buf[1]) buf[0] = (char)toupper((unsigned char)buf[0]);   /* "b" -> "B" */
            return buf;
        }
    return buf;
}

int input_key_from_name(const char *name)
{
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (strcasecmp(KEYS[i].name, name) == 0) return KEYS[i].code;
    if (name[0] && !name[1] && isalnum((unsigned char)name[0])) return tolower((unsigned char)name[0]);
    return 0;
}

const char *input_key_name(int code, char *buf, size_t n)
{
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (KEYS[i].code == code) { snprintf(buf, n, "%s", KEYS[i].name); return buf; }
    snprintf(buf, n, "%c", code);
    return buf;
}

void input_rebind(input_map *m, input_action a, input_device d, int slot, int code)
{
    if (a < 0 || a >= ACT_COUNT || d < 0 || d >= DEV_COUNT || slot < 0 || slot >= INPUT_BINDINGS) return;
    m->code[a][d][slot] = code;
}

void input_defaults(input_map *m)
{
    memset(m, 0, sizeof *m);
    m->code[ACT_UP][DEV_KEYBOARD][0]    = PLAT_KEY_UP;    m->code[ACT_UP][DEV_KEYBOARD][1]    = 'w';
    m->code[ACT_DOWN][DEV_KEYBOARD][0]  = PLAT_KEY_DOWN;  m->code[ACT_DOWN][DEV_KEYBOARD][1]  = 's';
    m->code[ACT_LEFT][DEV_KEYBOARD][0]  = PLAT_KEY_LEFT;  m->code[ACT_LEFT][DEV_KEYBOARD][1]  = 'a';
    m->code[ACT_RIGHT][DEV_KEYBOARD][0] = PLAT_KEY_RIGHT; m->code[ACT_RIGHT][DEV_KEYBOARD][1] = 'd';
    m->code[ACT_ACTION][DEV_KEYBOARD][0] = 'z';  m->code[ACT_ACTION][DEV_MOUSE][0] = 1;
    m->code[ACT_MENU][DEV_KEYBOARD][0]   = 'x';  m->code[ACT_MENU][DEV_MOUSE][0]   = 3;
    m->code[ACT_BAG][DEV_KEYBOARD][0]    = 'b';
    m->code[ACT_EQUIP][DEV_KEYBOARD][0]  = 'e';
    m->code[ACT_WORK][DEV_KEYBOARD][0]   = 'l';
    m->code[ACT_PARTY][DEV_KEYBOARD][0]  = 'c';
    m->code[ACT_PROPS][DEV_KEYBOARD][0]  = 'p';
    for (int i = 0; i < 4; i++) m->code[ACT_BELT1 + i][DEV_KEYBOARD][0] = '1' + i;
    m->code[ACT_RUN][DEV_KEYBOARD][0] = PLAT_KEY_SHIFT; m->code[ACT_RUN][DEV_KEYBOARD][1] = PLAT_KEY_SHIFT_R;
}

static void parse_list(int *dst, const char *val, input_device d)
{
    char tmp[160];
    snprintf(tmp, sizeof tmp, "%s", val);
    memset(dst, 0, INPUT_BINDINGS * sizeof *dst);
    int n = 0;
    for (char *tok = strtok(tmp, ","); tok && n < INPUT_BINDINGS; tok = strtok(NULL, ",")) {
        while (isspace((unsigned char)*tok)) tok++;
        int code = d == DEV_KEYBOARD ? input_key_from_name(tok) : atoi(tok);
        if (code) dst[n++] = code;
    }
}

void input_load(input_map *m, const config *c)
{
    char key[64];
    for (int a = 0; a < ACT_COUNT; a++)
        for (int d = 0; d < DEV_COUNT; d++) {
            snprintf(key, sizeof key, "%s.%s", DEV_PREFIX[d], ACT_NAME[a]);
            const char *v = cfg_get(c, key, NULL);
            if (v) parse_list(m->code[a][d], v, (input_device)d);
        }
}

void input_store(const input_map *m, config *c)
{
    char key[64], val[160], nm[32];
    for (int a = 0; a < ACT_COUNT; a++)
        for (int d = 0; d < DEV_COUNT; d++) {
            val[0] = 0;
            for (int s = 0; s < INPUT_BINDINGS; s++) {
                int code = m->code[a][d][s];
                if (!code) continue;
                if (d == DEV_KEYBOARD) input_key_name(code, nm, sizeof nm);
                else snprintf(nm, sizeof nm, "%d", code);
                if (val[0]) strncat(val, ",", sizeof val - strlen(val) - 1);
                strncat(val, nm, sizeof val - strlen(val) - 1);
            }
            snprintf(key, sizeof key, "%s.%s", DEV_PREFIX[d], ACT_NAME[a]);
            cfg_set(c, key, val);
        }
}

int input_lookup(const input_map *m, input_device d, int code)
{
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < INPUT_BINDINGS; s++)
            if (m->code[a][d][s] == code && code) return a;
    return -1;
}
