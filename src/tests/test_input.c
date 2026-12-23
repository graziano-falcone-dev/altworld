#include <string.h>
/* test_input.c - rebind dei tasti e file di configurazione unico. */
#include <stdio.h>
#include "../engine/input.h"
#include "../engine/keymenu.h"

static int key(keymenu *k, input_map *m, int code)
{
    plat_event e = { PLAT_EV_KEY_DOWN, code, 0, 0, 0 };
    return keymenu_event(k, m, &e);
}

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

int main(void)
{
    input_map m;
    input_defaults(&m);
    CHECK(input_lookup(&m, DEV_KEYBOARD, 'w') == ACT_UP, "default W = su");
    CHECK(input_lookup(&m, DEV_KEYBOARD, PLAT_KEY_LEFT) == ACT_LEFT, "default freccia sinistra");
    CHECK(input_lookup(&m, DEV_MOUSE, 1) == ACT_ACTION && input_lookup(&m, DEV_MOUSE, 3) == ACT_MENU, "mouse");
    CHECK(input_lookup(&m, DEV_KEYBOARD, 'k') == -1, "tasto libero");
    CHECK(input_lookup(&m, DEV_KEYBOARD, 'b') == ACT_BAG && input_lookup(&m, DEV_KEYBOARD, 'e') == ACT_EQUIP,
          "scorciatoie borsa ed equipaggiamento");
    {
        char kb[16];
        CHECK(!strcmp(input_first_key(&m, ACT_EQUIP, kb, sizeof kb), "E"), "tasto mostrato nel menu");
    }

    input_rebind(&m, ACT_ACTION, DEV_KEYBOARD, 0, 'k');
    config c = { .n = 0 };
    input_store(&m, &c);
    CHECK(cfg_save(&c, "test/altworld.cfg") == 0, "salva configurazione");

    config c2 = { .n = 0 };
    input_map m2;
    input_defaults(&m2);
    CHECK(cfg_load(&c2, "test/altworld.cfg") == 0, "ricarica configurazione");
    input_load(&m2, &c2);
    CHECK(input_lookup(&m2, DEV_KEYBOARD, 'k') == ACT_ACTION, "rebind persistito");
    CHECK(input_lookup(&m2, DEV_KEYBOARD, 'z') == -1, "vecchio tasto liberato");
    CHECK(input_lookup(&m2, DEV_KEYBOARD, PLAT_KEY_UP) == ACT_UP, "frecce intatte");

    /* menu opzioni: azione -> "q", rebind del mouse, conflitti tolti, salva */
    keymenu k;
    input_defaults(&m);
    keymenu_open(&k);
    CHECK(k.open && k.sel == ACT_UP, "menu aperto sulla prima azione");
    for (int i = 0; i < ACT_ACTION; i++) key(&k, &m, PLAT_KEY_DOWN);
    CHECK(k.sel == ACT_ACTION, "navigazione con le frecce");
    key(&k, &m, PLAT_KEY_RETURN);
    CHECK(k.waiting, "attende il tasto");
    plat_event f1 = { PLAT_EV_KEY_DOWN, 0xffbe, 0, 0, 0 };          /* F1: nome non salvabile */
    keymenu_event(&k, &m, &f1);
    CHECK(k.waiting && input_lookup(&m, DEV_KEYBOARD, 0xffbe) == -1, "tasto non supportato rifiutato");
    CHECK(key(&k, &m, 'w') && !k.waiting, "assegnato W all'azione");
    CHECK(input_lookup(&m, DEV_KEYBOARD, 'w') == ACT_ACTION, "W ora e' azione");
    CHECK(input_lookup(&m, DEV_KEYBOARD, PLAT_KEY_UP) == ACT_UP, "su resta sulla freccia");
    key(&k, &m, PLAT_KEY_RETURN);
    CHECK(key(&k, &m, PLAT_KEY_ESC) && !k.waiting && k.open, "Esc annulla l'attesa, il menu resta aperto");
    /* mouse: dispositivo, poi menu sul pulsante 2 */
    while (k.sel != KM_ROW_DEVICE) key(&k, &m, PLAT_KEY_DOWN);
    key(&k, &m, PLAT_KEY_RETURN);
    CHECK(k.dev == DEV_MOUSE, "configurazione del mouse");
    while (k.sel != ACT_MENU) key(&k, &m, PLAT_KEY_UP);
    key(&k, &m, PLAT_KEY_RETURN);
    plat_event b2 = { PLAT_EV_MOUSE_DOWN, 0, 2, 0, 0 };
    keymenu_event(&k, &m, &b2);
    CHECK(input_lookup(&m, DEV_MOUSE, 2) == ACT_MENU, "menu sul pulsante centrale");
    gfx_image *img = gfx_create(320, 240);
    keymenu_draw(&k, &m, img);
    CHECK(img->px[25 * 320 + 25] != 0, "menu disegnato");
    gfx_destroy(img);
    while (k.sel != KM_ROW_SAVE) key(&k, &m, PLAT_KEY_DOWN);
    key(&k, &m, PLAT_KEY_RETURN);
    CHECK(k.saved && !k.open, "salva ed esci");
    printf(fails ? "input: %d FALLITI\n" : "input: OK\n", fails);
    return fails != 0;
}
