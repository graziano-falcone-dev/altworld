#include "npc.h"

#include <math.h>
#include <string.h>

void npc_init(npc_state *n, npc_type t)
{
    n->type = t;
    n->loyalty = t == NPC_GOLEM ? 100.0 : 0.0;
    n->companion = t == NPC_GOLEM;               /* il golem non e' un essere vivente: fisso al 100% */
}

double npc_care_rate(npc_care c)
{
    static const double R[] = { 0.0, 0.98, 1.02, 1.83, 2.14 };
    return (c >= 0 && c <= CARE_MEAT_ROAST) ? R[c] : 0.0;
}

void npc_apply_care(npc_state *n, npc_care c, double days)
{
    if (n->type == NPC_GOLEM || days <= 0) return;
    n->loyalty += npc_care_rate(c) * days;
    if (n->loyalty >= 100.0) { n->loyalty = 100.0; n->companion = 1; }
}

void npc_reduce_loyalty(npc_state *n, double amount)
{
    if (n->type == NPC_GOLEM || amount <= 0) return;
    n->loyalty -= amount;
    if (n->loyalty <= 0.0) { n->loyalty = 0.0; n->companion = 0; }   /* torna schiavo o mercenario */
    else if (n->loyalty < 100.0) n->companion = 0;
}

int npc_days_to_companion(npc_care c)
{
    double r = npc_care_rate(c);
    if (r <= 0) return -1;
    return (int)ceil(100.0 / r - 1e-9);
}

void npc_body_init(npc_body *b) { b->hp = NPC_BASE_HP; b->resistance = NPC_BASE_RESISTANCE; b->agility = NPC_BASE_AGILITY; }

static const char *TASK_NAME[TASK_COUNT] = { "none", "mine", "hunt" };
const char *npc_task_name(int t) { return t >= 0 && t < TASK_COUNT ? TASK_NAME[t] : "none"; }
int npc_task_parse(const char *s)
{
    for (int i = 0; i < TASK_COUNT; i++) if (strcmp(TASK_NAME[i], s) == 0) return i;
    return -1;
}

void npc_apply_work(npc_type t, npc_body *b, npc_task task, double hours)
{
    if (t == NPC_GOLEM || hours <= 0) return;             /* il golem non e' vivo: non cresce */
    switch (task) {
    case TASK_MINE: b->hp += 0.5 * hours; b->resistance += 0.3 * hours; break;
    case TASK_HUNT: b->agility += 0.4 * hours; b->hp += 0.3 * hours; b->resistance += 0.2 * hours; break;
    default: break;
    }
}

long guardian_stat(long base) { return base * GUARDIAN_MULT; }

int property_may_enter(int has_key, int has_guardian, const char *password, const char *given)
{
    if (!has_key) return 0;
    if (!has_guardian) return 1;
    if (!password || !password[0]) return 1;     /* guardiano senza parola d'ordine: basta la chiave */
    return given && strcmp(password, given) == 0;
}

vote_result vote_tally(const int *votes, int n)
{
    int count[8] = { 0 };
    vote_result r = { 0, 0 };
    for (int i = 0; i < n; i++)
        if (votes[i] >= 0 && votes[i] <= 7) count[votes[i]]++;
    for (int v = 0; v < 8; v++)
        if (count[v] > 0 && count[v] >= r.voters) { r.voters = count[v]; r.value = v; }   /* >= : a parita' vince il piu' alto */
    return r;
}

double vote_cost_pct(double base, int voters)
{
    double c = base - voters;
    return c < 0 ? 0 : c;
}

double vote_damage(double base, int voters) { return base * (1.0 + 0.01 * voters); }

double incapacity_days(double severity)
{
    if (severity < 0) severity = 0;
    if (severity > 1) severity = 1;
    return severity * MAX_INCAPACITY_DAYS;
}

life_state life_state_at(int64_t start, double days, int64_t now, int rescued)
{
    if (rescued) return ALIVE;
    double elapsed_days = (double)(now - start) / 86400.0;
    if (elapsed_days < 0) return ALIVE;
    /* il timer scorre anche con il giocatore offline: oltre 5 giorni reali = morte definitiva */
    if (elapsed_days > MAX_INCAPACITY_DAYS) return DEAD_FOR_GOOD;
    return elapsed_days < days ? INCAPACITATED : ALIVE;
}

void mark_add(mark_state *m, double d) { if (d > 0) m->mark_days += d; }
int  mark_can_trade_with_npc(const mark_state *m)   { return m->mark_days <= 0; }
int  mark_can_use_rescue_stone(const mark_state *m) { return m->mark_days <= 0; }

int mark_loses_character(const mark_state *m, double incap_days, int rescued_by_player)
{
    return m->mark_days > incap_days && !rescued_by_player;
}

int respawn_due(int64_t died, int64_t now, int timer_s) { return now - died >= timer_s; }
