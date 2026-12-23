/* db.h - accesso a MariaDB (protocollo SQL) per stato del mondo e personaggi. */
#ifndef ALTW_DB_H
#define ALTW_DB_H

#include "../logic/logic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct altdb altdb;

typedef struct {
    const char *host, *socket, *user, *pass, *name;   /* socket non vuoto ha la precedenza su host; "nome:porta" = TCP */
    int         port;
} db_config;

typedef struct {
    int  id;
    char name[32];
    int  gx, gy, dir;
    long long incap_start;   /* 0 = non inabile */
    double    incap_days;
    long long mark_until;    /* marchio: scadenza in secondi Unix, 0 = nessuno */
} db_character;

LG_API altdb *db_open(const db_config *cfg, char *err, size_t errn);
LG_API void   db_close(altdb *db);
LG_API void   db_thread_init(void);       /* da chiamare nei thread che usano la connessione */
LG_API void   db_thread_end(void);
/* Esegue un file SQL (istruzioni separate da ';' a fine riga). */
LG_API int    db_exec_file(altdb *db, const char *path);
LG_API int    db_exec(altdb *db, const char *sql);
/* Carica collisioni, trigger e oggetti fissi nel mondo logico. Ritorna righe caricate o -1. */
LG_API int    db_load_world(altdb *db, lworld *lw);
/* 1 trovato, 0 assente, -1 errore. */
LG_API int    db_character_load(altdb *db, const char *name, db_character *out);
LG_API int    db_character_save(altdb *db, db_character *ch);   /* upsert, aggiorna ch->id */
/* Statistiche: crea la riga con i default se manca. steps = passi totali. */
typedef struct { int strength, agility, dexterity, intellect, luck; long steps; } db_stats;
LG_API int  db_stats_load(altdb *db, int char_id, db_stats *out);
LG_API int  db_stats_save(altdb *db, int char_id, const db_stats *st);
/* Abilita': livello e punti; assente = livello 0, punti 0. */
LG_API int  db_skill_load(altdb *db, int char_id, const char *skill, int *level, long *points);
LG_API int  db_skill_save(altdb *db, int char_id, const char *skill, int level, long points);
/* Inventario di materie prime. Il saldo non scende mai sotto zero (UPDATE condizionato). */
LG_API long db_inv_get(altdb *db, int char_id, const char *item);
LG_API int  db_inv_add(altdb *db, int char_id, const char *item, long delta);   /* 0 ok, -1 saldo insufficiente */
typedef struct { int id; char kind[16]; char material[24]; int level; } db_item;
LG_API int  db_item_create(altdb *db, int char_id, const char *kind, const char *material, int level);  /* id o -1 */
LG_API int  db_item_get(altdb *db, int char_id, int id, db_item *out);       /* 1 trovato, 0 no, -1 errore */
LG_API int  db_item_delete(altdb *db, int char_id, int id);
LG_API int  db_item_set_level(altdb *db, int char_id, int id, int level);
LG_API int  db_item_set_equipped(altdb *db, int char_id, int id, int on);
/* Oggetti indossati dal personaggio; ritorna quanti (al massimo max) o -1. */
LG_API int  db_items_equipped(altdb *db, int char_id, db_item *out, int max);
/* Elenco: callback per riga; ritorna righe o -1. kind: "inv" per materie prime, "items" per oggetti. */
typedef void (*db_row_fn)(void *ctx, const char *a, const char *b, const char *c, const char *d);
LG_API int  db_inv_list(altdb *db, int char_id, db_row_fn fn, void *ctx);
LG_API int  db_items_list(altdb *db, int char_id, db_row_fn fn, void *ctx);
/* Pietre incastonate. count: numero di pietre dell'oggetto (-1 errore). add: nel primo slot libero.
 * list: righe (item_id, slot, gem) degli oggetti del personaggio. move: sposta in `to` le pietre di `from`
 * finche' c'e' posto (to_slots); le restanti tornano nell'inventario come gem_<nome>. Ritorna le spostate. */
LG_API int  db_item_gem_count(altdb *db, int item_id);
LG_API int  db_item_gem_add(altdb *db, int item_id, const char *gem);
LG_API int  db_item_gems_list(altdb *db, int char_id, db_row_fn fn, void *ctx);
/* Pietre di un oggetto (nomi, nell'ordine degli slot): ritorna quante o -1. */
LG_API int  db_item_gems_get(altdb *db, int item_id, char (*out)[32], int max);
LG_API int  db_item_gems_move(altdb *db, int char_id, int from, int to, int to_slots);
/* Gemme composte. find: per configurazione (1 trovata, 0 no, -1 errore). create: ritorna l'id (o quello gia'
 * esistente se un altro l'ha appena creata). get: per id. list: righe (id, gemme, nome, configurazione) delle
 * composte che il personaggio ha in inventario o incastonate. name_used: 1 se una rosa ha gia' quel nome. */
typedef struct { int id, gems, creator_id; char config[256], name[25]; } db_composite;
LG_API int  db_composite_find(altdb *db, const char *config, db_composite *out);
LG_API int  db_composite_create(altdb *db, db_composite *in);
LG_API int  db_composite_get(altdb *db, int id, db_composite *out);
LG_API int  db_composites_list(altdb *db, int char_id, db_row_fn fn, void *ctx);
LG_API int  db_composite_name_used(altdb *db, const char *name);
LG_API int  db_items_count(altdb *db, int char_id, const char *kind_not);        /* oggetti diversi da kind_not */
/* Livello della borsa migliore del personaggio, 0 se non ne ha. */
LG_API int  db_best_bag_level(altdb *db, int char_id);
/* Posti in borsa: pile d'inventario (esclusi monete e chiavi) piu' oggetti costruiti non indossati. */
LG_API int  db_slots_used(altdb *db, int char_id);
/* Livelli delle borse indossate (al massimo max, dal piu' alto); ritorna quante. */
LG_API int  db_bags_equipped(altdb *db, int char_id, int *levels, int max);
LG_API int  db_ground_add(altdb *db, int owner_id, int gx, int gy, const char *item, long qty, long long now);
/* Raccoglie da terra: le voci che si hanno gia' (e monete e chiavi) sempre, al massimo new_kinds voci nuove.
 * Ritorna le voci raccolte; *left le voci rimaste a terra. */
LG_API int  db_ground_take_limited(altdb *db, int char_id, int gx, int gy, int new_kinds, int *left);
/* NPG di un personaggio. */
typedef struct {
    int    id, owner_id, type, companion, care, follow;
    char   name[32];
    double loyalty;
    long long care_since;
    double hp, resistance, agility;     /* esperienza */
    int    task;
    long long task_since;
} db_npc;
LG_API int  db_npc_create(altdb *db, db_npc *n);                         /* compila n->id; 0 ok */
LG_API int  db_npcs_load(altdb *db, int owner_id, db_npc *out, int max);  /* righe o -1 */
LG_API int  db_npc_save(altdb *db, const db_npc *n);
LG_API int  db_npc_delete(altdb *db, int owner_id, int id);
/* Agricoltura. db_garden_owner: proprietario del riquadro coltivabile (0 pubblico), -1 se non e' un giardino. */
typedef struct { int id, gx, gy, owner_id; char species[24]; long long sown, last_harvest; } db_plant;
LG_API int  db_garden_owner(altdb *db, int gx, int gy);
LG_API int  db_plants_load(altdb *db, db_plant *out, int max);           /* righe o -1 */
LG_API int  db_plant_create(altdb *db, db_plant *p);                      /* compila p->id; 0 ok */
LG_API int  db_plant_set_harvest(altdb *db, int id, long long when);
LG_API int  db_plant_delete(altdb *db, int id);
/* Proprieta' e ingressi controllati. */
typedef struct { int id, owner_id, guardian_npc; char name[32]; char guard_hash[130]; } db_property;
typedef struct { int gx, gy, property_id; } db_property_cell;
LG_API int  db_properties_load(altdb *db, db_property *out, int max);              /* righe o -1 */
/* Zone consacrate (niente PvP). */
typedef struct { int x1, y1, x2, y2; char name[24]; } db_safezone;
LG_API int  db_safe_zones_load(altdb *db, db_safezone *out, int max);             /* righe o -1 */
LG_API int  db_property_cells_load(altdb *db, db_property_cell *out, int max);     /* righe o -1 */
LG_API int  db_property_set_guard(altdb *db, int id, int npc_id, const char *hash);  /* hash "" = nessuna parola */
/* Id del personaggio con quel nome, 0 se assente, -1 errore. */
LG_API int  db_character_id(altdb *db, const char *name);
/* Risorse del mondo (alberi, rocce). */
typedef struct { int id, gx, gy, respawn_s; char kind[16]; long long planted, regrow_at; } db_resource;
LG_API int  db_resources_load(altdb *db, db_resource *out, int max);       /* righe o -1 */
LG_API int  db_resource_save(altdb *db, const db_resource *r);             /* planted e regrow_at */
/* Oggetti a terra. drop_all: tutto l'inventario del personaggio finisce a terra in (gx,gy); ritorna le voci.
 * take: tutte le voci del riquadro passano nell'inventario; ritorna le voci prese.
 * counts: (gx, gy, voci) per riquadro con oggetti. expire: toglie quelli caduti prima di `before`. */
LG_API int  db_ground_drop_all(altdb *db, int char_id, int gx, int gy, long long now);
LG_API int  db_ground_take(altdb *db, int char_id, int gx, int gy);
LG_API int  db_ground_count(altdb *db, int gx, int gy);
LG_API int  db_ground_counts(altdb *db, db_row_fn fn, void *ctx);
LG_API int  db_ground_expire(altdb *db, long long before);
/* Punti di comparsa dei mob (tabella spawns). */
typedef struct { int gx, gy, count, level, respawn_s; char kind[32]; } db_spawn;
LG_API int  db_spawns_load(altdb *db, db_spawn *out, int max);          /* righe o -1 */
/* Morte definitiva: cancella personaggio, statistiche, abilita', inventario e oggetti. */
LG_API int  db_character_wipe(altdb *db, int char_id);
/* Account. */
typedef struct {
    int  id;
    char username[32], pass_hash[130], email[84], machine_hash[130], reset_hash[130];
    long long reset_expires;
    int  reset_tries;
} db_account;
/* 0 creato, -2 nome o e-mail gia' in uso, -1 errore. */
LG_API int  db_account_create(altdb *db, const char *user, const char *pass_hash, const char *email, const char *machine_hash);
LG_API int  db_account_get(altdb *db, const char *user, db_account *out);        /* 1 trovato, 0 no, -1 errore */
LG_API int  db_account_set_password(altdb *db, const char *user, const char *pass_hash);
LG_API int  db_account_set_reset(altdb *db, const char *user, const char *code_hash, long long expires, int tries);
LG_API int  db_account_reset_tries(altdb *db, const char *user, int tries);
LG_API const char *db_error(altdb *db);

#ifdef __cplusplus
}
#endif
#endif
