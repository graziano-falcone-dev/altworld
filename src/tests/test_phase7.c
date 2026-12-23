/* test_phase7.c - stagioni, piante, alberi, meteo (timestamp sintetici). */
#include <stdio.h>
#include "../rules/life.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)

#define H (3600)

int main(void)
{
    /* t = 0 e' mezzanotte UTC: primavera */
    CHECK(life_agri_season(0) == SEASON_SPRING && life_agri_season(6 * H - 1) == SEASON_SPRING, "primavera 0-6h");
    CHECK(life_agri_season(6 * H) == SEASON_SUMMER && life_agri_season(12 * H) == SEASON_AUTUMN, "estate/autunno");
    CHECK(life_agri_season(18 * H) == SEASON_WINTER && life_agri_season(24 * H) == SEASON_SPRING, "inverno e nuovo anno");
    CHECK(life_hour(13 * H + 59) == 13, "ora di gioco 1:1");

    /* pomodoro: semina in primavera, raccolto estate e autunno, poi sparisce */
    const plant_species *tom = plant_find("pomodoro");
    CHECK(tom && plant_can_sow(tom, 1 * H) == 0 && plant_can_sow(tom, 7 * H) == -1, "pomodoro: si semina in primavera");
    int64_t sown = 1 * H;
    CHECK(plant_stage_at(tom, sown, 3 * H) == PLANT_GROWING, "pomodoro cresce in primavera");
    CHECK(plant_stage_at(tom, sown, 8 * H) == PLANT_RIPE, "pomodoro maturo in estate");
    CHECK(plant_stage_at(tom, sown, 14 * H) == PLANT_RIPE, "pomodoro maturo in autunno");
    CHECK(plant_stage_at(tom, sown, 20 * H) == PLANT_GROWING, "fuori stagione di raccolta");
    CHECK(plant_stage_at(tom, sown, sown + AGRI_YEAR_S) == PLANT_DEAD, "annuale: dopo un anno sparisce");

    /* cocomero: semina estate, raccolto autunno e inverno */
    const plant_species *cc = plant_find("cocomero");
    CHECK(plant_can_sow(cc, 7 * H) == 0 && plant_can_sow(cc, 1 * H) == -1, "cocomero: estate");
    CHECK(plant_stage_at(cc, 7 * H, 14 * H) == PLANT_RIPE && plant_stage_at(cc, 7 * H, 20 * H) == PLANT_RIPE, "cocomero autunno/inverno");

    /* melo: perenne, un anno di crescita, poi frutti ogni primavera, 20 anni di vita */
    const plant_species *melo = plant_find("melo");
    CHECK(plant_can_sow(melo, 20 * H) == 0, "melo in qualsiasi stagione");
    int64_t m = 20 * H;                                   /* seminato in inverno */
    CHECK(plant_stage_at(melo, m, m + 6 * H) == PLANT_GROWING, "primo anno: solo crescita");
    int64_t spring2 = 2 * AGRI_YEAR_S + 1 * H;            /* primavera del secondo anno dopo la semina */
    CHECK(plant_stage_at(melo, m, spring2) == PLANT_RIPE, "melo matura la primavera dopo");
    CHECK(plant_stage_at(melo, m, spring2 + 8 * H) == PLANT_FALLOW, "melo fuori stagione");
    CHECK(plant_stage_at(melo, m, m + 20LL * AGRI_YEAR_S) == PLANT_DEAD, "melo vive 20 anni");
    const plant_species *pino = plant_find("pino");
    CHECK(pino->lifespan_years == 100, "pino 100 anni");

    /* estrattore di semi */
    CHECK(plant_find("melo")->seed_yield == 1 && plant_find("cavolo")->seed_yield == 2 &&
          plant_find("cocomero")->seed_yield == 5 && plant_find("pomodoro")->seed_yield == 9 &&
          plant_find("carota")->seed_yield == 9 && plant_find("pannocchia")->seed_yield == 9, "rese semi");

    /* alberi: 1 minuto = 1 anno */
    CHECK(tree_age_years(0, 59) == 0 && tree_age_years(0, 60) == 1 && tree_age_years(0, 50 * 60) == 50, "invecchiamento");
    CHECK(tree_is_dry(50, 0) && !tree_is_dry(49, 0) && !tree_is_dry(500, 1), "alberi normali seccano a 50, querce no");
    CHECK(tree_min_cut_level(99, 1) == 0 && tree_min_cut_level(100, 1) == 50 && tree_min_cut_level(1000, 1) == 200, "livello per tagliare");
    CHECK(tree_min_cut_level(5000, 0) == 0, "alberi comuni: chiunque");

    /* meteo */
    CHECK(weather_parse_code("{\"current\":{\"weathercode\": 63, \"x\":1}}") == 63, "parse json");
    CHECK(weather_parse_code("{\"a\":1}") == -1, "json senza codice");
    CHECK(weather_parse_code("{\"current_units\":{\"weather_code\":\"wmo code\"},\"current\":{\"weather_code\":71}}") == 71,
          "risposta Open-Meteo: salta le unita'");
    CHECK(weather_from_wmo(0) == WX_CLEAR && weather_from_wmo(61) == WX_RAIN && weather_from_wmo(73) == WX_SNOW &&
          weather_from_wmo(95) == WX_STORM && weather_from_wmo(45) == WX_FOG, "mappa codici");
    CHECK(weather_for_zone(WX_SNOW, ZONE_COLD, SEASON_WINTER) == WX_SNOW, "neve in zona fredda d'inverno");
    CHECK(weather_for_zone(WX_SNOW, ZONE_HOT, SEASON_WINTER) == WX_RAIN, "zona calda: pioggia");
    CHECK(weather_for_zone(WX_SNOW, ZONE_COLD, SEASON_SUMMER) == WX_RAIN, "estate: pioggia");
    CHECK(trees_bare(ZONE_HOT, SEASON_WINTER) && trees_bare(ZONE_COLD, SEASON_WINTER) && !trees_bare(ZONE_TEMPERATE, SEASON_SPRING), "alberi spogli");

    /* meteo casuale: sempre valido, neve solo in zone fredde d'inverno, persistente quando r < 550 */
    CHECK(weather_random_next(WX_RAIN, ZONE_TEMPERATE, SEASON_SPRING, 100) == WX_RAIN, "persistenza del meteo");
    int snow_cold = 0, snow_other = 0, seen[6] = { 0 };
    for (unsigned r = 0; r < 1000; r++) {
        weather a = weather_random_next(WX_CLEAR, ZONE_COLD, SEASON_WINTER, r);
        weather b = weather_random_next(WX_CLEAR, ZONE_TEMPERATE, SEASON_SUMMER, r);
        CHECK(a >= WX_CLEAR && a <= WX_STORM && b >= WX_CLEAR && b <= WX_STORM, "meteo nel dominio");
        snow_cold += a == WX_SNOW; snow_other += b == WX_SNOW;
        seen[b]++;
    }
    CHECK(snow_cold > 0 && snow_other == 0, "neve solo in zone fredde d'inverno");
    CHECK(seen[WX_CLEAR] > seen[WX_STORM] && seen[WX_STORM] > 0, "distribuzione plausibile");
    printf(fails ? "fase 7: %d FALLITI\n" : "fase 7: OK\n", fails);
    return fails != 0;
}
