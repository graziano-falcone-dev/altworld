/* test_phase8.c - fedelta', guardiano, voto distribuito, morte e marchio. */
#include <math.h>
#include <stdio.h>
#include "../rules/npc.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

int main(void)
{
    /* fedelta' */
    CHECK(NEAR(npc_care_rate(CARE_BREAD_WATER), 0) && NEAR(npc_care_rate(CARE_STRAW_BED), 0.98) &&
          NEAR(npc_care_rate(CARE_NORMAL_BED), 1.02) && NEAR(npc_care_rate(CARE_LUXURY_BED), 1.83) &&
          NEAR(npc_care_rate(CARE_MEAT_ROAST), 2.14), "tassi giornalieri");
    npc_state n;
    npc_init(&n, NPC_SLAVE);
    npc_apply_care(&n, CARE_BREAD_WATER, 30);
    CHECK(NEAR(n.loyalty, 0) && !n.companion, "pane e acqua: nessuna crescita");
    npc_apply_care(&n, CARE_MEAT_ROAST, 10);
    CHECK(NEAR(n.loyalty, 21.4), "10 giorni di arrosto");
    npc_apply_care(&n, CARE_MEAT_ROAST, 100);
    CHECK(NEAR(n.loyalty, 100) && n.companion, "100% = compagno definitivo");
    npc_reduce_loyalty(&n, 30);
    CHECK(NEAR(n.loyalty, 70) && !n.companion, "scende sotto 100: non piu' compagno definitivo");
    npc_reduce_loyalty(&n, 500);
    CHECK(NEAR(n.loyalty, 0) && !n.companion, "0%: torna schiavo");
    CHECK(npc_days_to_companion(CARE_LUXURY_BED) == 55 && npc_days_to_companion(CARE_BREAD_WATER) == -1, "giorni al 100%");
    npc_state g;
    npc_init(&g, NPC_GOLEM);
    npc_reduce_loyalty(&g, 50);
    CHECK(NEAR(g.loyalty, 100) && g.companion, "golem: fedelta' fissa 100%");

    /* guardiano */
    CHECK(guardian_stat(30) == 30000 && guardian_stat(20) == 20000, "x1000 su HP e scudo");
    CHECK(!property_may_enter(0, 0, "", "") && property_may_enter(1, 0, "", ""), "senza guardiano basta la chiave");
    CHECK(!property_may_enter(1, 1, "drago", "lupo") && property_may_enter(1, 1, "drago", "drago"), "parola d'ordine");
    CHECK(!property_may_enter(0, 1, "drago", "drago"), "parola giusta ma senza chiave");

    /* voto distribuito */
    int v1[] = { 5, 5, 5, 6, 6, 6 };
    vote_result r = vote_tally(v1, 6);
    CHECK(r.value == 6 && r.voters == 3, "parita' 3-3: vince il valore piu' alto");
    int v2[] = { 2, 7, 2, 4 };
    r = vote_tally(v2, 4);
    CHECK(r.value == 2 && r.voters == 2, "maggioranza semplice");
    int v3[] = { 3 };
    r = vote_tally(v3, 1);
    CHECK(r.value == 3 && r.voters == 1, "un solo giocatore");
    int v4[] = { 9, -1 };
    CHECK(vote_tally(v4, 2).voters == 0, "voti non validi ignorati");
    CHECK(NEAR(vote_cost_pct(10, 3), 7) && NEAR(vote_cost_pct(2, 5), 0), "costo energia");
    CHECK(NEAR(vote_damage(100, 3), 103) && NEAR(vote_damage(100, 1), 101), "danno +1% per votante");

    /* morte, soccorso, marchio */
    CHECK(NEAR(incapacity_days(1.0), 5) && NEAR(incapacity_days(7), 5) && NEAR(incapacity_days(0.2), 1), "tetto 5 giorni");
    int64_t t0 = 1000000;
    CHECK(life_state_at(t0, 1.0, t0 + 3600, 0) == INCAPACITATED, "inabile");
    CHECK(life_state_at(t0, 1.0, t0 + 2 * 86400, 0) == ALIVE, "inabilita' finita");
    CHECK(life_state_at(t0, 5.0, t0 + 6 * 86400, 0) == DEAD_FOR_GOOD, "oltre 5 giorni senza soccorso");
    CHECK(life_state_at(t0, 5.0, t0 + 6 * 86400, 1) == ALIVE, "soccorso");
    mark_state m = { 0 };
    CHECK(mark_can_trade_with_npc(&m) && mark_can_use_rescue_stone(&m), "senza marchio");
    mark_add(&m, 5); mark_add(&m, 5);
    CHECK(NEAR(m.mark_days, 10), "marchio cumulativo");
    CHECK(!mark_can_trade_with_npc(&m) && !mark_can_use_rescue_stone(&m), "marchiato: niente NPG ne' pietra");
    mark_state m6 = { 6 };
    CHECK(mark_loses_character(&m6, 5, 0) && !mark_loses_character(&m6, 5, 1), "marchio 6 giorni, inabile 5, nessun soccorso");

    CHECK(!respawn_due(100, 150, 60) && respawn_due(100, 160, 60), "respawn");

    printf(fails ? "fase 8: %d FALLITI\n" : "fase 8: OK\n", fails);
    return fails != 0;
}
