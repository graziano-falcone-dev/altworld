/* rules.h - regole di gioco: statistiche, abilita', carico, caduta, crafting, gemme, borsa.
 * Solo logica: nessuna grafica e nessun accesso al database. Valori dal documento di specifica;
 * dove la specifica e' ambigua o aperta la funzione lo dichiara nel commento. */
#ifndef ALTW_RULES_H
#define ALTW_RULES_H

#include "../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RL_API PLAT_EXPORT

/* ---- statistiche ---- */
typedef struct {
    int strength, agility, dexterity, intellect, luck;   /* punti base */
} stats;

/* Valori derivati, in percentuale o punti secondo il campo. */
typedef struct {
    double dexterity_eff;        /* destrezza con bonus agilita': +1% della base ogni 30 punti agilita' */
    double vitality;             /* base * (1 + .3%F + .2%I + .1%(A+D)) */
    double stamina_regen_mult;   /* 1 + .3% per punto di F, A, I sommati */
    double extra_hit_pct;        /* agilita': +0.1% numero colpi e colpi parabili ogni 5 punti */
    double parry_hit_bonus_pct;  /* intelletto: +0.1% parata e colpo a segno ogni 3 punti */
    double dot_reduction_s;      /* intelletto: -0.3 s durata DOT ogni 6 punti (punto aperto: s o %) */
    double heal_speed_pct;       /* intelletto: +0.1% guarigione e ripresa energia ogni 8 punti */
    double carry_capacity;       /* 30 + forza (PLACEHOLDER: la specifica non fissa il coefficiente) */
    double move_speed_pct;       /* agilita': velocita' di spostamento, +0.1% per punto, max 60% (PLACEHOLDER) */
} derived_stats;

RL_API void stats_derive(const stats *s, double vitality_base, derived_stats *out);
/* Con forza >= peso equipaggiato, ogni 4 punti oltre danno +0.2% alle stat di arma e armatura. */
RL_API double strength_surplus_bonus_pct(int strength, double equipped_weight);

/* ---- consumabili, buff e DOT ---- */
typedef enum { BUFF_STRENGTH = 0, BUFF_AGILITY, BUFF_DEXTERITY, BUFF_INTELLECT, BUFF_LUCK, BUFF_COUNT } buff_stat;
RL_API const char *buff_stat_name(int stat);
/* Cibo e pozioni (voci d'inventario). Valori PLACEHOLDER: la specifica dice solo che cibo e pozioni danno buff
 * temporanei e che ogni frutto ha stat diverse. stat = -1: nessun buff. */
typedef struct { const char *item; int heal; int stat; int amount; int duration_s; int cures_dot; } consumable;
RL_API const consumable *consumable_find(const char *item);

typedef enum { DOT_POISON = 0, DOT_BLEED, DOT_BURN, DOT_FROST, DOT_COUNT } dot_kind;
RL_API const char *dot_name(int kind);
/* Durata effettiva: base meno la riduzione dell'intelletto (0,3 s ogni 6 punti), mai sotto 1 secondo. */
RL_API double dot_duration_s(double base_s, int intellect);
/* Effetto inflitto dal colpo di un mob di quel tipo; -1 se nessuno. dps e durata base in uscita (PLACEHOLDER). */
RL_API int    mob_dot(const char *kind, double *dps, double *base_s);

/* ---- abilita' ed esperienza ---- */
/* Punti per lasciare il livello n (n >= 0): 30 per il livello 0, poi xp(n) con xp(1)=30,
 * xp(n) = xp(n-1) + floor(xp(n-1)/3). Interpretazione letterale della specifica. */
RL_API long skill_cost(int level);
/* Aggiunge punti; ritorna i livelli guadagnati. *level e *points vengono aggiornati. */
RL_API int  skill_add(int *level, long *points, long gained);

/* ---- caduta ---- */
/* Percentuale della vita persa (tetto 100) con la tabella 1m=10, 2m=20, 3m=30, 4m=60, 5m=110.
 * Effetto agilita': PLACEHOLDER (ogni 100 punti agilita' tolgono 1 m): formula esatta aperta. */
RL_API int fall_damage_pct(int meters, int agility);

/* ---- carico e armature ---- */
typedef enum { ARM_LIGHT = 0, ARM_HYBRID, ARM_HEAVY } armor_class;
typedef enum { PIECE_HELM = 0, PIECE_CHEST, PIECE_BOOTS, PIECE_GLOVES, PIECE_BRACERS, PIECE_PAULDRONS } armor_piece;
RL_API int armor_weight(armor_class c, armor_piece p);
#define BASE_CARRY 30

/* ---- materiali, oggetti, ricette ---- */
typedef enum {
    MAT_COPPER = 0, MAT_ZINC, MAT_LEAD, MAT_BRASS, MAT_STEEL, MAT_SILVER, MAT_GOLD,
    MAT_WHITE_STEEL, MAT_PRECIOUS_STEEL, MAT_LEATHER, MAT_COUNT
} material;

typedef enum {
    IT_SWORD = 0, IT_SHIELD, IT_GLOVES, IT_BOOTS, IT_PAULDRONS, IT_CHEST, IT_PANTS, IT_HELM, IT_BAG,
    IT_AXE, IT_MACE, IT_DAGGER, IT_SPEAR, IT_COUNT
} item_kind;

typedef struct {
    int ingots;          /* lingotti del materiale dell'oggetto */
    int silver_ingots;   /* acciaio bianco: lingotti d'argento */
    int strips;          /* strisce di pelle */
    int planks;          /* tavole di legno */
    int leather;         /* pezzi di cuoio */
} recipe_cost;

/* Nomi per rete e database ("sword", "copper"...). Ritornano -1 se sconosciuto. */
RL_API const char *item_kind_name(item_kind k);
RL_API const char *material_name(material m);
RL_API int         item_kind_parse(const char *s);
RL_API int         material_parse(const char *s);
/* Materiale dei lingotti consumati dalla ricetta (spada di acciaio bianco: acciaio). */
RL_API material    recipe_ingot_material(item_kind k, material m);

/* 0 se la ricetta esiste, -1 se non definita (es. spada di acciaio prezioso: punto aperto). */
RL_API int recipe_cost_for(item_kind k, material m, recipe_cost *out);
#define SHIELD_PLANKS 3       /* PLACEHOLDER: la specifica non fissa il numero di tavole */

typedef struct { item_kind kind; material mat; int level; } item;     /* livello 1-5 */
typedef struct { int ingots, silver_ingots, strips, planks, leather; } inventory;

typedef enum { FUSE_OK = 0, FUSE_NO_WORKBENCH, FUSE_NOT_TWINS, FUSE_MAX_LEVEL, FUSE_MISSING_MATERIALS, FUSE_NO_RECIPE } fuse_result;
/* ---- equipaggiamento ---- */
typedef enum { EQ_NONE = -1, EQ_HELM = 0, EQ_CHEST, EQ_PANTS, EQ_BOOTS, EQ_GLOVES, EQ_PAULDRONS, EQ_SHIELD, EQ_WEAPON,
               EQ_COUNT } equip_slot;
RL_API equip_slot  item_equip_slot(item_kind k);               /* EQ_NONE per la borsa */
RL_API const char *equip_slot_name(equip_slot e);
/* Peso di un oggetto equipaggiato. Armature dalla tabella della specifica (cuoio = leggera, metalli = pesante);
 * pantaloni come stivali, spada 4 e scudo 6: PLACEHOLDER (punto aperto "Pesi e ricette"). */
RL_API double      item_weight(item_kind k, material m);
/* Lo scudo si usa solo con spada a una mano, pugnale o lancia: ascia e mazza no. */
RL_API int         shield_allowed_with(item_kind weapon);

/* Carattere di un'arma da mischia (PLACEHOLDER: la specifica elenca le categorie, non i valori). Il danno per colpo
 * cresce con il peso, la cadenza cala: a parita' di livello le armi si equivalgono, cambia il modo di usarle. */
typedef struct {
    item_kind kind;
    double attack;        /* attacco per livello */
    double weight;
    int    cadence_pct;   /* attesa fra due colpi, rispetto alla spada (100) */
    int    stamina_pct;   /* costo in stamina, rispetto alla spada (100) */
    int    reach;         /* riquadri: la lancia arriva a 2 */
    double crit_pct;      /* critico in piu' (pugnale) */
    double pierce_pct;    /* parte della difesa ignorata (mazza) */
    int    ingots, strips, planks;   /* ricetta di livello 1 */
} weapon_info;
RL_API const weapon_info *weapon_find(int kind);     /* NULL se non e' un'arma */
RL_API int                item_is_weapon(int kind);
/* Difesa che resta al bersaglio contro quell'arma (kind < 0: mani nude). */
RL_API double             weapon_defense_left(int kind, double defense);

/* Livello massimo di un oggetto: 5, la borsa 20. */
RL_API int item_max_level(item_kind k);
/* Fusione di due oggetti identici (stesso tipo, materiale, livello) al banco di lavoro.
 * Scudi e armature consumano in piu' i materiali della ricetta dall'inventario. */
RL_API fuse_result item_fuse(const item *a, const item *b, int at_workbench, inventory *inv, item *out);

/* ---- gemme ---- */
/* Slot per gemme di un oggetto di quel materiale e livello (1-5). */
RL_API int gem_slots(material m, int level);

/* Gemme singole: rarita' e bonus una volta lavorate. Il bonus e' una percentuale sulle statistiche dell'oggetto
 * in cui la gemma e' incastonata (attacco dell'arma, difesa di armatura e scudo), cioe' su quanto l'oggetto da'
 * al personaggio. Dalla specifica (chiarita dall'utente): quarzo +1%, ambra +5%, diamante +5%; gli altri valori
 * sono PLACEHOLDER. */
typedef enum { GEM_COMMON = 0, GEM_UNCOMMON, GEM_RARE } gem_rarity;
typedef struct { const char *name; gem_rarity rarity; double bonus_pct; } gem_info;
RL_API const gem_info *gem_find(const char *name);          /* NULL se sconosciuta */
RL_API const gem_info *gem_list(int *count);
/* Slot per pietre di un oggetto: armi e armature da gem_slots, la borsa da bag_stone_slots. */
RL_API int item_stone_slots(item_kind k, material m, int level);

typedef struct { const char *name; int rare_gems; int jeweler_level; int stat_base; int stat_bonus; } composite_gem;
RL_API const composite_gem *composite_gems(int *count);
/* Bonus percentuale di una composta da n gemme: stat_base + stat_bonus (a tre 3+1 = 4% ... rosa 15+5 = 20%). */
RL_API double composite_bonus_pct(int n_gems);
/* Statistiche che un oggetto indossato da' al personaggio, prima delle gemme. PLACEHOLDER (formule di
 * combattimento: punto aperto): attacco dell'arma da weapon_find (spada 2 per livello); difesa di armature e scudo = peso x livello / 2. */
RL_API double item_attack(item_kind k, int level);
RL_API double item_defense(item_kind k, material m, int level);
/* Moltiplicatore delle statistiche dell'oggetto: 1 + (bonus delle gemme + bonus di forza in eccesso) / 100. */
RL_API double item_stat_mult(double gems_pct, double strength_surplus_pct);
/* Danno subito con quella difesa: danno x 100 / (100 + difesa). PLACEHOLDER. */
RL_API double armor_reduce(double damage, double defense);

/* ---- valuta (PLACEHOLDER: la specifica non la definisce) ---- */
#define COIN_ITEM "coin"
/* Prezzo in monete di una merce del mercante, -1 se non in vendita. */
RL_API int  shop_price(const char *item);
/* Merci in vendita: nome della i-esima, NULL oltre la fine. */
RL_API const char *shop_item(int i);
/* Monete lasciate da un mob di quel livello (livello x 2). */
RL_API int  mob_coin_drop(int level);

/* ---- combattimento (formule PLACEHOLDER: la specifica le lascia aperte) ---- */
typedef enum { WC_RANGED = 0, WC_LONG_MELEE, WC_CLOSE_MELEE, WC_UNARMED } weapon_class;
/* Categoria dell'arma impugnata: la lancia e' mischia a lunga portata, le altre ravvicinata; kind < 0 = mani nude. */
RL_API weapon_class item_weapon_class(int kind);
/* Probabilita' (%) di colpire: 75 + 0,2 x destrezza effettiva + bonus parata/colpo dell'intelletto
 * + 0,5 x livello dell'abilita' - 0,1 x agilita' del bersaglio, fra 5 e 95. */
RL_API double combat_hit_pct(const stats *att, int skill_level, int target_agility);
/* Parata (%) di chi ha scudo o arma: 5 + 0,1 x destrezza + bonus dell'intelletto, massimo 75; 0 se non puo'. */
RL_API double combat_parry_pct(const stats *def, int can_parry);
/* Danno base: 5 + attacco dell'oggetto + stat della categoria / 5 (forza in mischia, destrezza a distanza;
 * a mani nude (forza + agilita') / 10) + 0,5 x livello dell'abilita'. */
RL_API double combat_damage(weapon_class wc, const stats *att, double item_attack, int skill_level);
RL_API double combat_crit_pct(int luck);                  /* fortuna x 0,1%, massimo 50 */
typedef struct { int hit, parried, crit, extra; double damage; } combat_result;
/* Risolve un colpo con quattro numeri uniformi in [0,1): colpo, parata, critico, colpo extra. La parata dimezza
 * il danno, il critico lo raddoppia, il colpo extra (probabilita' extra_hit_pct dell'agilita') lo somma ancora.
 * def puo' essere NULL (bersaglio senza statistiche: niente parata). La difesa si applica dopo (armor_reduce). */
RL_API combat_result combat_resolve(weapon_class wc, const stats *att, int skill_level, double item_attack,
                                    int target_agility, const stats *def, int def_can_parry, const double r[4]);
/* Gemma composta da n gemme rare; NULL se nessuna ha quel numero di pietre. */
RL_API const composite_gem *composite_for(int n_gems);
/* Gemma non comune "di grossa taglia" da cui si taglia una gemma rara (rawgem_big_<sorgente>); NULL se non rara.
 * Abbinamenti PLACEHOLDER: rubino -> rubino stellato, berillo -> smeraldo, quarzo pregiato -> diamante. */
RL_API const char *rare_gem_source(const char *rare);
/* Configurazione canonica di una composta: nomi ordinati e separati da virgola (stessa configurazione = stesso
 * nome della rosa). Ritorna il numero di gemme, -1 se una non e' rara o sconosciuta, -2 se il buffer non basta. */
RL_API int  composite_config(const char *const *gems, int n, char *out, int out_size);
/* 1 se il nome (della rosa, visibile a tutti) contiene una parola offensiva, anche con lettere ripetute,
 * maiuscole, separatori o cifre al posto di lettere (0->o, 1->i, 3->e, 4->a, 5->s, 7->t). */
RL_API int  name_offensive(const char *name);

/* ---- borsa ---- */
#define BAG_MAX_LEVEL 20
/* Slot al livello n (1-20): slot(n) = slot(n-1) + n + bonus, slot(1)=5; il bonus si somma a ogni passo. */
RL_API int    bag_slots(int level, int bonus);
/* Riduzione percentuale del peso del contenuto: 0 fino al livello 5, 0.6% al 6, poi raddoppia, tetto 100. */
RL_API double bag_weight_reduction_pct(int level);
/* Numero di slot per pietre di stat: 1 ai livelli 10 e 15 e 20 cumulativi (0,1,2,3). */
RL_API int    bag_stone_slots(int level);

#ifdef __cplusplus
}
#endif
#endif
