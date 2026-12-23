/* life.h - tempo di gioco, stagioni, agricoltura, alberi, meteo. Funzioni pure sul timestamp:
 * lo stato si ricava per differenza con l'orologio reale, anche a server spento. */
#ifndef ALTW_LIFE_H
#define ALTW_LIFE_H

#include <stdint.h>
#include "rules.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { SEASON_SPRING = 0, SEASON_SUMMER, SEASON_AUTUMN, SEASON_WINTER } season;

#define AGRI_YEAR_S   86400        /* 1 anno agricolo = 24 ore reali */
#define AGRI_SEASON_S (AGRI_YEAR_S / 4)
#define TREE_YEAR_S   60           /* alberi: 1 minuto reale = 1 anno */

/* Stagione dell'anno agricolo e ora di gioco (0-23, 1:1 con l'orologio) per un timestamp UTC. */
RL_API season life_agri_season(int64_t ts);
RL_API int    life_hour(int64_t ts);

typedef struct {
    const char *name;
    int  perennial;
    int  sow_mask;        /* bit per stagione in cui si puo' piantare (0 = qualsiasi) */
    int  harvest_mask;    /* bit per stagione di raccolta */
    int  lifespan_years;  /* anni agricoli di vita (annuali: 1) */
    int  seed_yield;      /* semi per frutto nell'estrattore */
} plant_species;
#define SEASON_BIT(s) (1 << (s))

RL_API const plant_species *plant_find(const char *name);
RL_API const plant_species *plant_list(int *count);

typedef enum { PLANT_GROWING = 0, PLANT_RIPE, PLANT_FALLOW, PLANT_DEAD } plant_stage;
/* Ritorna -1 se non si puo' piantare in questa stagione. */
RL_API int         plant_can_sow(const plant_species *p, int64_t now);
/* PLANT_RIPE: raccoglibile ora; FALLOW: matura ma fuori stagione di raccolta; DEAD: scomparsa. */
RL_API plant_stage plant_stage_at(const plant_species *p, int64_t sown, int64_t now);

typedef enum { TREE_GROWING = 0, TREE_ANCIENT, TREE_MILLENNIAL } tree_class;
RL_API int  tree_age_years(int64_t planted, int64_t now);
/* Livello minimo di abilita' per tagliare: 0 comune, 50 secolare (>=100 anni), 200 millenaria (>=1000).
 * Soglie 100/1000 non ancora confermate nella specifica. */
RL_API int  tree_min_cut_level(int age_years, int is_oak);
/* Gli alberi normali seccano a 50 anni. */
RL_API int  tree_is_dry(int age_years, int is_oak);

/* Alberi spontanei: stadio ricavato dall'eta' (1 minuto reale = 1 anno).
 * Comuni: seccano a 50 anni, marciscono in humus a 60 e ne nasce un nuovo albero a 70 (60 e 70: PLACEHOLDER).
 * Querce: non seccano; secolari a 100 anni, millenarie a 1000. */
typedef enum { TREE_ST_YOUNG = 0, TREE_ST_DRY, TREE_ST_HUMUS, TREE_ST_ANCIENT, TREE_ST_MILLENNIAL } tree_stage;
#define TREE_HUMUS_AGE 60
#define TREE_RENEW_AGE 70
RL_API tree_stage tree_stage_at(int age_years, int is_oak);

/* Rocce: resa di uno scavo. `r` e' un numero casuale uniforme in [0, 1000000).
 * Pietra sempre; un minerale con probabilita' (PLACEHOLDER) rame 20%, ferro 15%, zinco 12%, piombo 10%,
 * argento 4%, oro 2% (due volte piu' raro dell'argento, dalla specifica); gemma non comune 3% (solo in miniera). */
typedef struct { int stone; const char *ore; const char *gem; } mining_yield;
RL_API mining_yield mining_roll(unsigned r);

/* Raffinazione: prodotto dall'inventario a una stazione (oggetto del mondo vicino). */
typedef struct {
    const char *product;     /* voce d'inventario prodotta */
    int         out_qty;
    const char *in1; int qty1;
    const char *in2; int qty2;   /* NULL se un solo ingrediente */
    const char *station;     /* "banco", "forno" */
} refine_recipe;
RL_API const refine_recipe *refine_find(const char *product);
RL_API const refine_recipe *refine_list(int *count);

/* Meteo. Codici WMO (stile servizi pubblici come Open-Meteo). */
typedef enum { WX_CLEAR = 0, WX_CLOUDS, WX_FOG, WX_RAIN, WX_SNOW, WX_STORM } weather;
typedef enum { ZONE_TEMPERATE = 0, ZONE_COLD, ZONE_HOT } climate_zone;
RL_API weather weather_from_wmo(int code);
/* Estrae "weathercode":N (o "weather_code":N) da un JSON; -1 se assente. */
RL_API int     weather_parse_code(const char *json);
/* Applica la zona: neve solo in zone fredde d'inverno (altrove diventa pioggia). */
RL_API weather weather_for_zone(weather w, climate_zone z, season s);
/* Meteo casuale finche' il servizio online non e' collegato: catena di Markov semplice.
 * `r` e' un numero casuale uniforme in [0, 1000). Con 55% resta il meteo precedente, altrimenti
 * estrae con pesi che dipendono da stagione e zona (neve solo in zone fredde d'inverno, temporali
 * piu' frequenti d'estate). Il risultato passa sempre da weather_for_zone. */
RL_API weather weather_random_next(weather prev, climate_zone z, season s, unsigned r);
/* Alberi spogli: inverno nelle zone fredde e calde, o sempre in zone calde in inverno. */
RL_API int     trees_bare(climate_zone z, season s);

#ifdef __cplusplus
}
#endif
#endif
