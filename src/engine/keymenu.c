#include "keymenu.h"
#include "font.h"

#include <stdio.h>
#include <string.h>

static const char *DEV_NAME[DEV_COUNT] = { "tastiera", "mouse", "joypad" };

void keymenu_open(keymenu *k)
{
    memset(k, 0, sizeof *k);
    k->open = 1;
    k->dev = DEV_KEYBOARD;
}

/* Un tasto e' accettato solo se il nome si rilegge uguale dal file di configurazione. */
static int key_storable(int code)
{
    char nm[32];
    return code > 0 && input_key_from_name(input_key_name(code, nm, sizeof nm)) == code;
}

/* Assegna il codice allo slot 0 dell'azione e lo toglie dalle altre azioni dello stesso dispositivo. */
static void assign(input_map *m, int act, input_device d, int code)
{
    for (int a = 0; a < ACT_COUNT; a++)
        for (int s = 0; s < INPUT_BINDINGS; s++)
            if (m->code[a][d][s] == code) m->code[a][d][s] = 0;
    input_rebind(m, (input_action)act, d, 0, code);
}

int keymenu_event(keymenu *k, input_map *m, const plat_event *ev)
{
    if (!k->open) return 0;
    if (k->waiting) {
        if (ev->type == PLAT_EV_KEY_DOWN && ev->key == PLAT_KEY_ESC) { k->waiting = 0; snprintf(k->msg, sizeof k->msg, "annullato"); return 1; }
        if (k->dev == DEV_KEYBOARD && ev->type == PLAT_EV_KEY_DOWN) {
            if (!key_storable(ev->key)) { snprintf(k->msg, sizeof k->msg, "tasto non supportato"); return 1; }
            assign(m, k->sel, DEV_KEYBOARD, ev->key);
            k->waiting = 0;
            snprintf(k->msg, sizeof k->msg, "assegnato");
            return 1;
        }
        if (k->dev == DEV_MOUSE && ev->type == PLAT_EV_MOUSE_DOWN && ev->button > 0) {
            assign(m, k->sel, DEV_MOUSE, ev->button);
            k->waiting = 0;
            snprintf(k->msg, sizeof k->msg, "assegnato");
            return 1;
        }
        return ev->type != PLAT_EV_CLOSE;
    }
    if (ev->type != PLAT_EV_KEY_DOWN) return ev->type != PLAT_EV_CLOSE && ev->type != PLAT_EV_KEY_UP;
    switch (ev->key) {
    case PLAT_KEY_UP:   k->sel = (k->sel + KM_ROWS - 1) % KM_ROWS; break;
    case PLAT_KEY_DOWN: k->sel = (k->sel + 1) % KM_ROWS; break;
    case PLAT_KEY_ESC:  k->open = 0; break;
    case PLAT_KEY_RETURN:
        if (k->sel < ACT_COUNT) {
            k->waiting = 1;
            snprintf(k->msg, sizeof k->msg, k->dev == DEV_MOUSE ? "premi un pulsante del mouse" : "premi un tasto");
        } else if (k->sel == KM_ROW_DEVICE) {
            k->dev = k->dev == DEV_KEYBOARD ? DEV_MOUSE : DEV_KEYBOARD;    /* joypad: accantonato */
        } else if (k->sel == KM_ROW_DEFAULTS) {
            input_defaults(m);
            snprintf(k->msg, sizeof k->msg, "valori predefiniti");
        } else {
            k->saved = 1;
            k->open = 0;
        }
        break;
    default: break;
    }
    return 1;
}

void keymenu_draw(const keymenu *k, const input_map *m, gfx_image *dst)
{
    if (!k->open) return;
    int x = 20, y = 20, w = dst->w - 40;
    gfx_panel(dst, x, y, w, 12 + KM_ROWS * 9 + 16);
    gfx_text(dst, x + 6, y + 4, "OPZIONI - TASTI", 0xE8C878, 1);
    char line[96], nm[32];
    for (int r = 0; r < KM_ROWS; r++) {
        int ly = y + 14 + r * 9;
        if (r == k->sel) { if (k->waiting) gfx_fill_rect(dst, x + 3, ly - 1, w - 6, 8, 0x804020); else gfx_select_bar(dst, x + 3, ly - 1, w - 6, 8); }
        if (r < ACT_COUNT) {
            int n = 0;                                  /* etichetta e tasti in due colonne (carattere proporzionale) */
            line[0] = 0;
            gfx_text(dst, x + 6, ly, input_action_label((input_action)r), 0xD8CCB0, 1);
            for (int s = 0; s < INPUT_BINDINGS; s++) {
                int code = m->code[r][k->dev][s];
                if (!code) continue;
                if (k->dev == DEV_KEYBOARD) input_key_name(code, nm, sizeof nm);
                else snprintf(nm, sizeof nm, "btn%d", code);
                n += snprintf(line + n, sizeof line - (size_t)n, " %s", nm);
                if (n >= (int)sizeof line - 1) break;
            }
        } else if (r == KM_ROW_DEVICE) {
            snprintf(line, sizeof line, "dispositivo: %s", DEV_NAME[k->dev]);
        } else if (r == KM_ROW_DEFAULTS) {
            snprintf(line, sizeof line, "ripristina predefiniti");
        } else {
            snprintf(line, sizeof line, "salva ed esci");
        }
        gfx_text(dst, r < ACT_COUNT ? x + 96 : x + 6, ly, line + (r < ACT_COUNT && line[0] == ' '), r < ACT_COUNT ? 0xE8D8A0 : 0xD8CCB0, 1);
    }
    if (k->msg[0]) gfx_text(dst, x + 4, y + 14 + KM_ROWS * 9 + 3, k->msg, 0xA0E0A0, 1);
}
