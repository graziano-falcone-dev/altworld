/* npc.h - fedelta' NPG, guardiano, voto distribuito sui mob, morte, soccorso e marchio. */
#ifndef ALTW_NPC_H
#define ALTW_NPC_H

#include <stdint.h>
#include "rules.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- fedelta' ---- */
typedef enum { NPC_MERCENARY = 0, NPC_SLAVE, NPC_GOLEM } npc_type;
typedef enum {
    CARE_BREAD_WATER = 0,   /* 0%    */
    CARE_STRAW_BED,         /* 0,98% */
    CARE_NORMAL_BED,        /* 1,02% */
    CARE_LUXURY_BED,        /* 1,83% */
    CARE_MEAT_ROAST         /* 2,14% */
} npc_care;

typedef struct {
    npc_type type;
    double   loyalty;       /* 0-100 */
    int      companion;     /* 1 = compagno definitivo */
} npc_state;

RL_API void   npc_init(npc_state *n, npc_type t);
RL_API double npc_care_rate(npc_care c);                    /* percentuale al giorno */
/* Applica `days` giorni di cura (anche frazionari). Golem: nessuna evoluzione. */
RL_API void   npc_apply_care(npc_state *n, npc_care c, double days);
/* Un punto di fedelta' in meno per ogni abbandono ecc.: riduzione esplicita, 0 = torna schiavo/mercenario. */
RL_API void   npc_reduce_loyalty(npc_state *n, double amount);
RL_API int    npc_days_to_companion(npc_care c);            /* giorni interi, -1 se non cresce mai */

/* ---- esperienza: lavoro e caccia ---- */
/* Dalla specifica: lo schiavo in miniera guadagna HP e resistenza, il mercenario a caccia agilita', HP e
 * resistenza; il golem non evolve. Valori di partenza (30 HP, 20 resistenza = scudo del guardiano) dall'esempio
 * della specifica; crescita oraria lineare PLACEHOLDER. Il compito vale per tutti i tipi viventi. */
typedef enum { TASK_NONE = 0, TASK_MINE, TASK_HUNT, TASK_COUNT } npc_task;
typedef struct { double hp, resistance, agility; } npc_body;
#define NPC_BASE_HP 30
#define NPC_BASE_RESISTANCE 20
#define NPC_BASE_AGILITY 10
RL_API void        npc_body_init(npc_body *b);
RL_API const char *npc_task_name(int t);                   /* "none", "mine", "hunt" */
RL_API int         npc_task_parse(const char *s);          /* -1 se sconosciuto */
/* Applica `hours` ore di compito (anche frazionarie). */
RL_API void        npc_apply_work(npc_type t, npc_body *b, npc_task task, double hours);

/* ---- guardiano ---- */
#define GUARDIAN_MULT 1000
RL_API long guardian_stat(long base);                       /* HP/scudo x1000 */
/* Entra solo con la chiave e, se c'e' un guardiano con parola d'ordine, con la parola giusta. */
RL_API int  property_may_enter(int has_key, int has_guardian, const char *password, const char *given);

/* ---- voto distribuito sui mob ---- */
typedef struct { int value; int voters; } vote_result;      /* value 0-7 */
/* Raccoglie i valori a 3 bit; piu' votato vince, a parita' il valore numerico piu' alto.
 * Ritorna voters=0 se non ci sono voti validi. */
RL_API vote_result vote_tally(const int *votes, int n);
/* Costo di energia ridotto di 1 punto percentuale per votante (mai sotto 0). */
RL_API double vote_cost_pct(double base_cost_pct, int voters);
/* Danno o critico +1% per votante. */
RL_API double vote_damage(double base_damage, int voters);

/* ---- morte, soccorso, marchio ---- */
#define MAX_INCAPACITY_DAYS 5.0
/* Giorni di inabilita' in base alla gravita' (0-1); tetto 5. */
RL_API double incapacity_days(double severity);
/* Stato di un personaggio inabile ricavato dai timestamp. */
typedef enum { ALIVE = 0, INCAPACITATED, DEAD_FOR_GOOD } life_state;
RL_API life_state life_state_at(int64_t incap_start_s, double incap_days, int64_t now_s, int rescued);

typedef struct { double mark_days; } mark_state;
/* Chi infierisce su un inabile accumula marchio pari ai giorni di inabilita' inflitti, cumulativo. */
RL_API void mark_add(mark_state *m, double inflicted_days);
RL_API int  mark_can_trade_with_npc(const mark_state *m);
RL_API int  mark_can_use_rescue_stone(const mark_state *m);
/* Perde il personaggio se il marchio supera l'inabilita' e nessun giocatore lo soccorre. */
RL_API int  mark_loses_character(const mark_state *m, double incap_days, int rescued_by_player);

/* ---- respawn ---- */
RL_API int  respawn_due(int64_t died_s, int64_t now_s, int timer_s);

#ifdef __cplusplus
}
#endif
#endif
