#include "life.h"

#include <stdlib.h>
#include <string.h>

season life_agri_season(int64_t ts)
{
    int64_t t = ts % AGRI_YEAR_S;
    if (t < 0) t += AGRI_YEAR_S;
    return (season)(t / AGRI_SEASON_S);
}

int life_hour(int64_t ts)
{
    int64_t t = ts % 86400;
    if (t < 0) t += 86400;
    return (int)(t / 3600);
}

static const plant_species PLANTS[] = {
    /* nome        perenne sow          raccolta                                    anni  semi */
    { "melo",      1, 0,                SEASON_BIT(SEASON_SPRING),                    20, 1 },
    { "pino",      1, 0,                SEASON_BIT(SEASON_AUTUMN),                   100, 0 },
    { "pomodoro",  0, SEASON_BIT(SEASON_SPRING), SEASON_BIT(SEASON_SUMMER) | SEASON_BIT(SEASON_AUTUMN), 1, 9 },
    { "cocomero",  0, SEASON_BIT(SEASON_SUMMER), SEASON_BIT(SEASON_AUTUMN) | SEASON_BIT(SEASON_WINTER), 1, 5 },
    { "cavolo",    0, SEASON_BIT(SEASON_AUTUMN), SEASON_BIT(SEASON_WINTER) | SEASON_BIT(SEASON_SPRING), 1, 2 },
    { "carota",    0, SEASON_BIT(SEASON_SPRING) | SEASON_BIT(SEASON_AUTUMN), SEASON_BIT(SEASON_SUMMER) | SEASON_BIT(SEASON_WINTER), 1, 9 },
    { "pannocchia",0, SEASON_BIT(SEASON_SPRING), SEASON_BIT(SEASON_SUMMER) | SEASON_BIT(SEASON_AUTUMN), 1, 9 },
};

const plant_species *plant_list(int *count)
{
    if (count) *count = (int)(sizeof PLANTS / sizeof PLANTS[0]);
    return PLANTS;
}

const plant_species *plant_find(const char *name)
{
    for (size_t i = 0; i < sizeof PLANTS / sizeof PLANTS[0]; i++)
        if (strcmp(PLANTS[i].name, name) == 0) return &PLANTS[i];
    return NULL;
}

int plant_can_sow(const plant_species *p, int64_t now)
{
    if (!p->sow_mask) return 0;               /* nessun vincolo di stagione */
    return (p->sow_mask & SEASON_BIT(life_agri_season(now))) ? 0 : -1;
}

plant_stage plant_stage_at(const plant_species *p, int64_t sown, int64_t now)
{
    int64_t age = now - sown;
    if (age < 0) age = 0;
    if (age >= (int64_t)p->lifespan_years * AGRI_YEAR_S) return PLANT_DEAD;
    /* perenni: il primo anno e' solo crescita; annuali: fruttificano nell'anno di semina */
    if (p->perennial && age < AGRI_YEAR_S) return PLANT_GROWING;
    int in_harvest = (p->harvest_mask & SEASON_BIT(life_agri_season(now))) != 0;
    if (!p->perennial) {
        /* annuale: matura quando arriva la stagione di raccolta dopo la semina */
        return in_harvest ? PLANT_RIPE : PLANT_GROWING;
    }
    return in_harvest ? PLANT_RIPE : PLANT_FALLOW;
}

int tree_age_years(int64_t planted, int64_t now)
{
    int64_t d = now - planted;
    return d < 0 ? 0 : (int)(d / TREE_YEAR_S);
}

int tree_min_cut_level(int age, int is_oak)
{
    if (!is_oak) return 0;
    if (age >= 1000) return 200;
    if (age >= 100) return 50;
    return 0;
}

int tree_is_dry(int age, int is_oak) { return !is_oak && age >= 50; }

weather weather_from_wmo(int c)
{
    if (c == 0 || c == 1) return WX_CLEAR;
    if (c == 2 || c == 3) return WX_CLOUDS;
    if (c == 45 || c == 48) return WX_FOG;
    if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return WX_RAIN;
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WX_SNOW;
    if (c >= 95 && c <= 99) return WX_STORM;
    return WX_CLOUDS;
}

int weather_parse_code(const char *json)
{
    static const char *KEYS[] = { "\"weathercode\"", "\"weather_code\"" };
    for (int k = 0; k < 2; k++)
        for (const char *q = json; (q = strstr(q, KEYS[k])) != NULL; q++) {
            const char *p = strchr(q, ':');
            if (!p) break;
            p++;
            while (*p == ' ') p++;
            if (*p >= '0' && *p <= '9') return atoi(p);   /* salta "weather_code":"wmo code" delle unita' */
        }
    return -1;
}

weather weather_for_zone(weather w, climate_zone z, season s)
{
    if (w == WX_SNOW && !(z == ZONE_COLD && s == SEASON_WINTER)) return WX_RAIN;
    return w;
}

int trees_bare(climate_zone z, season s)
{
    return s == SEASON_WINTER && (z == ZONE_COLD || z == ZONE_HOT);
}

weather weather_random_next(weather prev, climate_zone z, season s, unsigned r)
{
    r %= 1000;
    if (r < 550) return weather_for_zone(prev, z, s);
    unsigned x = (r - 550) * 100 / 450;              /* 0..99 */
    int w[6];                                        /* pesi, somma 100 */
    w[WX_CLEAR] = 40; w[WX_CLOUDS] = 28; w[WX_FOG] = 6; w[WX_RAIN] = 20; w[WX_SNOW] = 0; w[WX_STORM] = 6;
    if (s == SEASON_SUMMER) { w[WX_CLEAR] += 12; w[WX_RAIN] -= 8; w[WX_STORM] += 4; w[WX_CLOUDS] -= 8; }
    if (s == SEASON_AUTUMN) { w[WX_RAIN] += 8; w[WX_FOG] += 6; w[WX_CLEAR] -= 14; }
    if (s == SEASON_WINTER) { w[WX_CLEAR] -= 10; w[WX_STORM] -= 4; w[WX_CLOUDS] += 4; w[WX_FOG] += 4; w[WX_RAIN] += 6 - 6; }
    if (z == ZONE_COLD && s == SEASON_WINTER) { w[WX_SNOW] = 24; w[WX_RAIN] -= 10; w[WX_CLEAR] -= 8; w[WX_CLOUDS] -= 6; }
    if (z == ZONE_HOT) { w[WX_CLEAR] += 15; w[WX_RAIN] -= 8; w[WX_CLOUDS] -= 7; w[WX_FOG] -= 0; }
    int total = 0;
    for (int i = 0; i < 6; i++) { if (w[i] < 0) w[i] = 0; total += w[i]; }
    unsigned pick = x * (unsigned)total / 100, acc = 0;
    for (int i = 0; i < 6; i++) {
        acc += (unsigned)w[i];
        if (pick < acc) return weather_for_zone((weather)i, z, s);
    }
    return WX_CLEAR;
}

tree_stage tree_stage_at(int age, int is_oak)
{
    if (is_oak) return age >= 1000 ? TREE_ST_MILLENNIAL : age >= 100 ? TREE_ST_ANCIENT : TREE_ST_YOUNG;
    if (age >= TREE_HUMUS_AGE) return TREE_ST_HUMUS;
    if (tree_is_dry(age, 0)) return TREE_ST_DRY;
    return TREE_ST_YOUNG;
}

mining_yield mining_roll(unsigned r)
{
    static const struct { const char *ore; unsigned per_million; } ORE[] = {
        { "ore_copper", 200000 }, { "ore_iron", 150000 }, { "ore_zinc", 120000 }, { "ore_lead", 100000 },
        { "ore_silver", 40000 }, { "ore_gold", 20000 },
    };
    static const char *GEM[] = { "rawgem_ruby", "rawgem_beryl", "rawgem_fine_quartz" };
    static const char *BIG[] = { "rawgem_big_ruby", "rawgem_big_beryl", "rawgem_big_fine_quartz" };
    mining_yield y = { 1 + (int)(r % 3), NULL, NULL };
    unsigned v = r % 1000000u, acc = 0;
    for (size_t i = 0; i < sizeof ORE / sizeof ORE[0]; i++) {
        acc += ORE[i].per_million;
        if (v < acc) { y.ore = ORE[i].ore; break; }
    }
    unsigned g = (r / 7u) % 1000u;                 /* estrazione indipendente per la gemma */
    if (g < 30) y.gem = GEM[g % 3];
    else if (g < 33) y.gem = BIG[g % 3];           /* grossa taglia: da qui si tagliano le gemme rare */
    return y;
}

static const refine_recipe REFINE[] = {
    /* pelle: 1 pelliccia grezza = 1 cuoio; 1 cuoio = 5 strisce (dalla specifica) */
    { "leather",            1, "raw_hide", 1,       NULL, 0,              "banco" },
    { "strips",             5, "leather", 1,        NULL, 0,              "banco" },
    { "planks",             2, "wood", 1,           NULL, 0,              "banco" },
    /* fusione dei minerali (2:1 PLACEHOLDER) e leghe (dalla specifica: ottone, acciai) */
    { "ingot_copper",       1, "ore_copper", 2,     NULL, 0,              "forno" },
    { "ingot_zinc",         1, "ore_zinc", 2,       NULL, 0,              "forno" },
    { "ingot_lead",         1, "ore_lead", 2,       NULL, 0,              "forno" },
    { "ingot_iron",         1, "ore_iron", 2,       NULL, 0,              "forno" },
    { "ingot_silver",       1, "ore_silver", 2,     NULL, 0,              "forno" },
    { "ingot_gold",         1, "ore_gold", 2,       NULL, 0,              "forno" },
    { "charcoal",           1, "dry_wood", 2,       NULL, 0,              "forno" },
    { "ingot_brass",        1, "ingot_copper", 1,   "ingot_zinc", 1,      "forno" },
    /* cucina (PLACEHOLDER): al fuoco della piazza o a un camino ("cucina"); ogni piatto cura e potenzia una stat */
    { "zuppa",              1, "fruit_pomodoro", 2, "fruit_carota", 1,    "fuoco" },
    { "carne_arrosto",      1, "raw_meat", 1,       NULL, 0,              "fuoco" },
    { "spiedino",           1, "raw_meat", 1,       "fruit_carota", 1,    "fuoco" },
    { "stufato",            2, "raw_meat", 2,       "fruit_cavolo", 1,    "fuoco" },
    { "polenta",            1, "fruit_pannocchia", 2, NULL, 0,            "fuoco" },
    { "torta_mele",         1, "fruit_melo", 2,     "fruit_pannocchia", 1, "fuoco" },
    { "macedonia",          1, "fruit_cocomero", 1, "fruit_melo", 1,      "fuoco" },
    { "zuppa_cavolo",       1, "fruit_cavolo", 2,   NULL, 0,              "fuoco" },
    { "pigne_tostate",      1, "fruit_pino", 2,     NULL, 0,              "fuoco" },
    /* pozioni: alambicco */
    { "pozione_forza",      1, "fruit_pannocchia", 2, "stone", 1,         "alambicco" },
    { "pozione_agilita",    1, "fruit_cocomero", 1, "fruit_carota", 1,    "alambicco" },
    { "antidoto",           1, "fruit_cavolo", 1,   "humus", 1,           "alambicco" },
    { "ingot_steel",        1, "ingot_iron", 1,     "charcoal", 1,        "forno" },
    { "ingot_white_steel",  1, "ingot_steel", 1,    "ingot_silver", 1,    "forno" },
    { "ingot_precious_steel", 1, "ingot_steel", 1,  "ingot_gold", 1,      "forno" },
};

const refine_recipe *refine_list(int *count)
{
    if (count) *count = (int)(sizeof REFINE / sizeof REFINE[0]);
    return REFINE;
}

const refine_recipe *refine_find(const char *product)
{
    for (size_t i = 0; i < sizeof REFINE / sizeof REFINE[0]; i++)
        if (strcmp(REFINE[i].product, product) == 0) return &REFINE[i];
    return NULL;
}
