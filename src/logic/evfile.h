/* evfile.h - file eventi di una mappa (.ev): collisioni, trigger, oggetti, punti di respawn.
 * Formato, una voce per riga ('#' commenti):
 *   block   gx gy maskLivelli
 *   trigger gx gy step|touch|action nome
 *   object  nome livello bloccante gx gy
 *   spawn   gx gy tipo numero livello respawn_secondi
 *   garden  gx gy id_proprietario            (riquadro coltivabile; 0 = pubblico)
 *   resource gx gy albero|quercia|roccia eta'_anni respawn_secondi
 *   scatter mx my albero|quercia|roccia percentuale respawn_secondi   (densita' per mappa, riquadri liberi)
 *   property id nome nome_proprietario
 *   door    gx gy id_proprieta'              (ingresso controllato da chiave e guardiano)
 *   safezone x1 y1 x2 y2 nome               (zona consacrata: chiesa, tempio, santuario, area di riposo; niente PvP)
 * Le coordinate sono globali (riquadro del mondo). */
#ifndef ALTW_EVFILE_H
#define ALTW_EVFILE_H

#include <stdio.h>
#include "logic.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EV_MAX 1024

typedef struct { int gx, gy, mask; } ev_block;
typedef struct { int gx, gy, kind; char name[LG_NAME_MAX]; } ev_trigger;
typedef struct { char name[LG_NAME_MAX]; int layer, blocking, gx, gy; } ev_object;
typedef struct { int gx, gy, count, level, respawn_s; char kind[32]; } ev_spawn;

typedef struct { int gx, gy, owner; } ev_garden;
typedef struct { int gx, gy, age, respawn_s; char kind[16]; } ev_resource;
typedef struct { int mx, my, percent, respawn_s; char kind[16]; } ev_scatter;
typedef struct { int id; char name[24], owner[24]; } ev_property;
typedef struct { int gx, gy, prop; } ev_door;
typedef struct { int x1, y1, x2, y2; char name[24]; } ev_safezone;

typedef struct {
    ev_block   blocks[EV_MAX];   int n_blocks;
    ev_garden  gardens[EV_MAX];  int n_gardens;
    ev_resource resources[EV_MAX]; int n_resources;
    ev_scatter scatters[64];     int n_scatters;
    ev_property props[64];       int n_props;
    ev_door    doors[EV_MAX];    int n_doors;
    ev_safezone safezones[64];   int n_safezones;
    ev_trigger triggers[EV_MAX]; int n_triggers;
    ev_object  objects[EV_MAX];  int n_objects;
    ev_spawn   spawns[EV_MAX];   int n_spawns;
} evfile;

/* Ritorna 0 ok, -1 file illeggibile, >0 numero di riga errata. Accumula nei contatori esistenti. */
LG_API int  ev_load(evfile *e, const char *path);
LG_API int  ev_save(const evfile *e, const char *path);
LG_API void ev_apply(const evfile *e, lworld *lw);
/* Scrive le istruzioni SQL equivalenti (INSERT) per il database del server. Le righe "scatter" diventano
 * risorse sui riquadri liberi della mappa con una distribuzione pseudo-casuale stabile (stesso file, stesso esito). */
LG_API void ev_to_sql(const evfile *e, FILE *out);
/* 1 se il tipo di risorsa e' valido (albero, quercia, roccia). */
LG_API int  ev_resource_kind_ok(const char *k);
/* Toglie le voci (blocco, giardino, risorsa, porta) del riquadro; ritorna quante. Per l'editor. */
LG_API int  ev_clear_cell(evfile *e, int gx, int gy);
/* Zona consacrata fra due angoli qualsiasi (ordinati qui); -1 se piena o nome non valido. Per l'editor. */
LG_API int  ev_safezone_add(evfile *e, int ax, int ay, int bx, int by, const char *name);
/* Toglie le zone consacrate che contengono il riquadro; ritorna quante. */
LG_API int  ev_safezone_remove_at(evfile *e, int gx, int gy);

#ifdef __cplusplus
}
#endif
#endif
