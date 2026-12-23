/* test_phase5.c - editor: estensione con copia bordi, file eventi, conversione SQL. Headless. */
#include <stdio.h>
#include <string.h>
#include "../engine/mapedit.h"
#include "../logic/evfile.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "test/assets5";
    altworld *w = world_open(dir, 3, 3, 32);
    static altmap m;                      /* ~ 20 KB: fuori dallo stack */

    /* mappa centrale (1,1) con un pattern riconoscibile sui bordi */
    map_init(&m, 32, "tiles.bmp");
    for (int i = 0; i < MAP_W; i++) {
        map_set_tile(&m, 0, i, 0, 10 + i);              /* riga alta */
        map_set_tile(&m, 0, i, MAP_H - 1, 100 + i);     /* riga bassa */
        map_set_tile(&m, 0, 0, i, 200 + i);             /* colonna sinistra */
        map_set_tile(&m, 0, MAP_W - 1, i, 300 + i);     /* colonna destra */
    }
    CHECK(map_set_tile(&m, 6, 0, 0, 1) == -1 && map_set_tile(&m, 0, 26, 0, 1) == -1, "limiti");
    CHECK(world_save_map(w, 1, 1, &m) == 0, "salva mappa centrale");
    CHECK(world_map(w, 1, 1) != NULL, "mappa centrale caricabile");

    /* estensione a sinistra (0,1): il suo bordo destro = colonna sinistra della centrale */
    altmap left;
    CHECK(map_extend(w, 0, 1, &left, 32, "tiles.bmp") == 1, "un solo vicino trovato (destra)");
    for (int y = 0; y < MAP_H; y++) CHECK(left.t[0][y][MAP_W - 1] == 200 + y, "bordo destro = colonna sinistra del vicino");
    CHECK(left.t[0][5][0] == 0, "bordo opposto libero");
    CHECK(world_save_map(w, 0, 1, &left) == 0, "salva estensione");

    /* estensione in basso a sinistra (0,2): sopra c'e' (0,1), a destra c'e' (1,2)? no -> solo sopra */
    altmap below;
    CHECK(map_extend(w, 0, 2, &below, 32, "tiles.bmp") == 1, "vicino sopra");
    CHECK(below.t[0][0][MAP_W - 1] == left.t[0][MAP_H - 1][MAP_W - 1], "riga alta = ultima riga del vicino");

    /* mappa con sinistra e sotto: (1,0) ha sotto la centrale (1,1) */
    altmap top;
    CHECK(map_extend(w, 1, 0, &top, 32, "tiles.bmp") == 1, "vicino sotto");
    for (int x = 1; x < MAP_W - 1; x++) CHECK(top.t[0][MAP_H - 1][x] == 10 + x, "bordo basso = riga alta del vicino");

    /* due vicini: (0,0) ha sotto (0,1) e a destra (1,0) dopo il salvataggio */
    CHECK(world_save_map(w, 1, 0, &top) == 0, "salva (1,0)");
    altmap both;
    CHECK(map_extend(w, 0, 0, &both, 32, "tiles.bmp") == 2, "due vicini");
    CHECK(both.t[0][MAP_H - 1][3] == left.t[0][0][3], "bordo basso uguale al vicino sotto");
    CHECK(both.t[0][7][MAP_W - 1] == top.t[0][7][0], "bordo destro uguale al vicino a destra");
    CHECK(world_save_map(w, 9, 9, &both) == -1, "fuori dal mondo rifiutato");

    /* file eventi: scrittura, rilettura, applicazione al mondo logico, SQL */
    static evfile e, r;
    e.n_blocks = 1;   e.blocks[0] = (ev_block){ 9, 10, 255 };
    e.n_triggers = 1; e.triggers[0].gx = 10; e.triggers[0].gy = 10; e.triggers[0].kind = LG_EV_STEP;
    strcpy(e.triggers[0].name, "entrata1");
    e.n_objects = 1;  strcpy(e.objects[0].name, "porta1"); e.objects[0].layer = 1; e.objects[0].blocking = 1;
    e.objects[0].gx = 10; e.objects[0].gy = 10;
    e.n_spawns = 1;   e.spawns[0] = (ev_spawn){ 5, 5, 3, 2, 300, "lupo" };
    char p[300];
    snprintf(p, sizeof p, "%s/map_1_1.ev", dir);
    CHECK(ev_save(&e, p) == 0, "ev_save");
    CHECK(ev_load(&r, p) == 0, "ev_load");
    CHECK(r.n_blocks == 1 && r.n_triggers == 1 && r.n_objects == 1 && r.n_spawns == 1, "conteggi dopo rilettura");
    CHECK(strcmp(r.spawns[0].kind, "lupo") == 0 && r.spawns[0].respawn_s == 300, "spawn");

    lworld *lw = lg_create(3, 3);
    ev_apply(&r, lw);
    CHECK(lg_blocked(lw, 9, 10, 1) && lg_blocked(lw, 10, 10, 1), "collisioni ed oggetti applicati");

    snprintf(p, sizeof p, "%s/bad.ev", dir);
    FILE *f = fopen(p, "w");
    fputs("block 1 2 3\ntrigger 1 2 sparo evil;drop\n", f);
    fclose(f);
    static evfile bad;
    CHECK(ev_load(&bad, p) == 2, "riga errata segnalata (2)");

    snprintf(p, sizeof p, "%s/out.sql", dir);
    f = fopen(p, "w");
    ev_to_sql(&r, f);
    fclose(f);
    size_t sz;
    char *sql = (char *)plat_file_read(p, &sz);
    CHECK(sql && strstr(sql, "INSERT INTO spawns") && strstr(sql, "REPLACE INTO triggers"), "SQL generato");
    plat_free(sql);

    /* voci del mondo vivo: giardini, risorse, densita' per mappa, proprieta' e porte */
    snprintf(p, sizeof p, "%s/vivo.ev", dir);
    f = fopen(p, "w");
    fputs("garden 3 4 0\nresource 5 5 quercia 150 600\nscatter 0 0 roccia 10 300\n"
          "property 1 casa1 alice\ndoor 10 10 1\nblock 0 0 255\nsafezone 2 2 4 6 tempio\n", f);
    fclose(f);
    static evfile v, v2;
    CHECK(ev_load(&v, p) == 0 && v.n_gardens == 1 && v.n_resources == 1 && v.n_scatters == 1 && v.n_props == 1 &&
          v.n_doors == 1 && v.n_safezones == 1 && v.safezones[0].y2 == 6, "voci nuove lette");
    snprintf(p, sizeof p, "%s/vivo2.ev", dir);
    CHECK(ev_save(&v, p) == 0 && ev_load(&v2, p) == 0 && v2.n_resources == 1 && !strcmp(v2.resources[0].kind, "quercia") &&
          v2.resources[0].age == 150 && !strcmp(v2.props[0].owner, "alice") && v2.doors[0].prop == 1 &&
          v2.n_safezones == 1 && !strcmp(v2.safezones[0].name, "tempio"), "salvataggio e rilettura");
    snprintf(p, sizeof p, "%s/vivo.sql", dir);
    f = fopen(p, "w");
    ev_to_sql(&v, f);
    fclose(f);
    sql = (char *)plat_file_read(p, &sz);
    int rocks = 0;
    for (const char *q = sql; q && (q = strstr(q, "'roccia'")); q++) rocks++;
    CHECK(sql && strstr(sql, "garden_cells") && strstr(sql, "property_cells") && strstr(sql, "INTO properties") &&
          strstr(sql, "'quercia', UNIX_TIMESTAMP() - 150 * 60") && strstr(sql, "INTO safe_zones (x1, y1, x2, y2, name) VALUES (2, 2, 4, 6, 'tempio')"),
          "SQL del mondo vivo");
    CHECK(rocks > 676 * 4 / 100 && rocks < 676 * 16 / 100, "scatter: circa il 10% dei riquadri");
    CHECK(!strstr(sql, "VALUES (0, 0, 'roccia'") && !strstr(sql, "VALUES (5, 5, 'roccia'"), "scatter evita i riquadri occupati");
    plat_free(sql);
    CHECK(ev_clear_cell(&v, 5, 5) == 1 && v.n_resources == 0, "cancellazione di un riquadro");
    CHECK(ev_safezone_add(&v, 9, 8, 7, 3, "chiesa") == 0 && v.safezones[1].x1 == 7 && v.safezones[1].y2 == 8,
          "zona consacrata con angoli in qualsiasi ordine");
    CHECK(ev_safezone_add(&v, 0, 0, 1, 1, "bad name") == -1, "nome di zona non valido");
    CHECK(ev_safezone_remove_at(&v, 8, 5) == 1 && v.n_safezones == 1 && !strcmp(v.safezones[0].name, "tempio"),
          "zona tolta dal riquadro interno");
    f = fopen(p, "w");
    fputs("resource 1 1 drago 1 1\n", f);
    fclose(f);
    static evfile bad2;
    CHECK(ev_load(&bad2, p) == 1, "risorsa sconosciuta rifiutata");

    lg_destroy(lw);
    world_close(w);
    printf(fails ? "fase 5: %d FALLITI\n" : "fase 5: OK\n", fails);
    return fails != 0;
}
