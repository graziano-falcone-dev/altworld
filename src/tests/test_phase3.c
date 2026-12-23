/* test_phase3.c - slot, traboccamento, collisioni, trigger, script con INCLUDE. Headless. */
#include <stdio.h>
#include <string.h>
#include "../logic/script.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); fails++; return; }
    fputs(text, f);
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "test/assets3";
    char p[300];

    /* script: file globale + file incluso (porta e interno) */
    snprintf(p, sizeof p, "%s/main.bas", dir);
    write_file(p, "REM punto d'ingresso\nINCLUDE \"casa.bas\"\nSUB ON_ACTION_cassa()\n    GAMELOG(\"cassa aperta\")\nEND SUB\n");
    snprintf(p, sizeof p, "%s/casa.bas", dir);
    write_file(p,
        "SUB ON_TOUCH_porta1()\n"
        "    IF ANIMATION(\"OPEN_DOOR\") THEN SETBLOCK(FINDOBJ(\"porta1\"), 0)\n"
        "END SUB\n"
        "SUB ON_STEP_entrata1()\n"
        "    r% = TELEPORT(ACTOR(), 30, 5)\n"
        "    GAMELOG(\"dentro\")\n"
        "END SUB\n"
        "SUB ON_STEP_uscita1()\n"
        "    r% = TELEPORT(ACTOR(), 11, 10)\n"
        "END SUB\n");

    lworld *lw = lg_create(2, 1);
    CHECK(lw != NULL, "lg_create");
    script *sc = script_create(lw);
    snprintf(p, sizeof p, "%s/main.bas", dir);
    CHECK(script_load(sc, p) == 0, "script_load con INCLUDE");
    if (fails) { printf("errore: %s\n", script_error(sc)); }
    CHECK(script_has_sub(sc, "ON_TOUCH_porta1") && script_has_sub(sc, "on_action_cassa"), "subroutine registrate");
    CHECK(script_call(sc, "ON_NON_ESISTE", 0) == 1, "subroutine assente");

    /* --- slot e traboccamento --- */
    int ids[10];
    for (int i = 0; i < 10; i++) {
        ids[i] = lg_obj_create(lw, 3, 0, "");
        int gx, gy;
        CHECK(lg_obj_place(lw, ids[i], 5, 5, &gx, &gy) == 0, "place");
        if (i < 9) CHECK(gx == 5 && gy == 5, "primi 9 oggetti nello stesso riquadro");
        else       CHECK(gx != 5 || gy != 5, "decimo trabocca");
        if (i == 9) CHECK((gx - 5) * (gx - 5) + (gy - 5) * (gy - 5) == 1, "nel riquadro adiacente piu' vicino");
    }
    CHECK(lg_slots_used(lw, 5, 5, 3) == 9, "9 slot usati");
    lg_obj_remove(lw, ids[0]);
    CHECK(lg_slots_used(lw, 5, 5, 3) == 8, "slot liberato");
    CHECK(lg_slots_used(lw, 5, 5, 2) == 0, "livelli indipendenti");

    /* --- mondo: casa con porta, trigger di ingresso, interno nella seconda mappa --- */
    int hero = lg_obj_create(lw, 1, 1, "eroe");
    lg_obj_place(lw, hero, 10, 12, NULL, NULL);
    int porta = lg_obj_create(lw, 1, 1, "porta1");
    lg_obj_place(lw, porta, 10, 10, NULL, NULL);
    lg_set_trigger(lw, 10, 10, LG_EV_STEP, "entrata1");
    lg_set_trigger(lw, 30, 6, LG_EV_STEP, "uscita1");   /* gradino davanti alla porta interna */
    lg_set_block(lw, 9, 10, 0xFF);                        /* muro a sinistra */

    int x, y;
    CHECK(lg_step(lw, hero, LG_DIR_UP) == 1, "passo libero");
    lg_obj_pos(lw, hero, &x, &y);
    CHECK(x == 10 && y == 11, "posizione dopo passo");
    CHECK(lg_step(lw, hero, LG_DIR_LEFT) == 1, "passo a sinistra");
    CHECK(lg_step(lw, hero, LG_DIR_UP) == 0, "muro statico blocca (9,10)");
    CHECK(lg_blocked(lw, 9, 10, 1) == 1, "lg_blocked");
    /* riposiziona davanti alla porta */
    lg_obj_place(lw, hero, 10, 11, NULL, NULL);
    script_log_clear(sc);
    CHECK(lg_step(lw, hero, LG_DIR_UP) == 0, "porta chiusa blocca");
    CHECK(strstr(script_log(sc), "ANIM:OPEN_DOOR") != NULL, "contatto: ON_TOUCH_porta1 eseguito");
    CHECK(lg_obj_blocking(lw, porta) == 0, "porta non piu' bloccante");

    /* ora la porta e' aperta: l'oggetto porta non blocca ma l'eroe condivide il riquadro */
    CHECK(lg_step(lw, hero, LG_DIR_UP) == 1, "passa sulla porta aperta");
    lg_obj_pos(lw, hero, &x, &y);
    CHECK(x == 30 && y == 5, "teletrasporto nell'interno (mappa adiacente)");
    CHECK(strstr(script_log(sc), "dentro") != NULL, "evento STEP entrata1 eseguito");

    /* uscita: gradino davanti alla porta interna */
    lg_obj_place(lw, hero, 30, 7, NULL, NULL);
    CHECK(lg_step(lw, hero, LG_DIR_UP) == 1, "passo sul gradino");
    lg_obj_pos(lw, hero, &x, &y);
    CHECK(x == 11 && y == 10, "ritorno all'esterno");

    /* ACTION su oggetto con nome */
    int cassa = lg_obj_create(lw, 3, 1, "cassa");
    lg_obj_place(lw, cassa, 11, 9, NULL, NULL);
    script_log_clear(sc);
    lg_action(lw, hero, LG_DIR_UP);
    CHECK(strstr(script_log(sc), "cassa aperta") != NULL, "ON_ACTION_cassa");

    /* bordo del mondo e catena infinita di teletrasporti */
    lg_obj_place(lw, hero, 0, 0, NULL, NULL);
    CHECK(lg_step(lw, hero, LG_DIR_LEFT) == 0 && lg_step(lw, hero, LG_DIR_UP) == 0, "bordo del mondo");
    lg_set_trigger(lw, 3, 3, LG_EV_STEP, "uscita1");
    lg_set_trigger(lw, 11, 10, LG_EV_STEP, "uscita1");
    CHECK(lg_teleport(lw, hero, 3, 3) == 0, "teletrasporti a catena terminano");

    script_destroy(sc);
    lg_destroy(lw);
    printf(fails ? "fase 3: %d FALLITI\n" : "fase 3: OK\n", fails);
    return fails != 0;
}
