#include "rules.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* ---- statistiche ---- */
void stats_derive(const stats *s, double vit_base, derived_stats *o)
{
    o->dexterity_eff = s->dexterity * (1.0 + 0.01 * (s->agility / 30));
    o->vitality = vit_base * (1.0 + 0.003 * s->strength + 0.002 * s->intellect +
                              0.001 * (s->agility + s->dexterity));
    o->stamina_regen_mult = 1.0 + 0.003 * (s->strength + s->agility + s->intellect);
    o->extra_hit_pct = 0.1 * (s->agility / 5);
    o->parry_hit_bonus_pct = 0.1 * (s->intellect / 3);
    o->dot_reduction_s = 0.3 * (s->intellect / 6);
    o->heal_speed_pct = 0.1 * (s->intellect / 8);
    o->move_speed_pct = s->agility > 0 ? (s->agility * 0.1 > 60.0 ? 60.0 : s->agility * 0.1) : 0.0;
    o->carry_capacity = BASE_CARRY + s->strength;
}

double strength_surplus_bonus_pct(int strength, double equipped_weight)
{
    double surplus = strength - equipped_weight;
    if (surplus < 4) return 0;
    return 0.2 * (int)(surplus / 4);
}

/* ---- abilita' ---- */
long skill_cost(int level)
{
    if (level <= 0) return 30;
    long xp = 30;                              /* xp(1) */
    for (int n = 2; n <= level; n++) xp += xp / 3;
    return xp;
}

int skill_add(int *level, long *points, long gained)
{
    int up = 0;
    if (gained < 0) gained = 0;
    *points += gained;
    while (*points >= skill_cost(*level)) {
        *points -= skill_cost(*level);
        (*level)++;
        up++;
    }
    return up;
}

/* ---- caduta ---- */
int fall_damage_pct(int meters, int agility)
{
    static const int T[] = { 0, 10, 20, 30, 60, 110 };
    int eff = meters - (agility > 0 ? agility / 100 : 0);
    if (eff <= 0) return 0;
    int pct = eff >= 5 ? T[5] : T[eff];
    return pct > 100 ? 100 : pct;
}

/* ---- armature ---- */
int armor_weight(armor_class c, armor_piece p)
{
    static const int HELM[3] = { 2, 5, 8 }, CHEST[3] = { 4, 7, 10 }, OTHER[3] = { 1, 3, 6 };
    if (c < 0 || c > 2) return -1;
    switch (p) {
    case PIECE_HELM:  return HELM[c];
    case PIECE_CHEST: return CHEST[c];
    default:          return OTHER[c];
    }
}

/* ---- armi ---- */
const weapon_info *weapon_find(int kind)
{
    static const weapon_info W[] = {
        /* tipo      att. peso cad. stam. port. crit pen.  ling. strisce tavole */
        { IT_SWORD,  2.0, 4.0, 100, 100,  1,    0,   0,    5, 5, 0 },     /* ricetta della specifica */
        { IT_AXE,    3.5, 5.0, 125, 125,  1,    0,   0,    3, 2, 2 },
        { IT_MACE,   4.0, 6.0, 140, 140,  1,    0,  50,    4, 2, 1 },
        { IT_DAGGER, 1.0, 1.5,  85,  60,  1,    8,   0,    2, 2, 0 },
        { IT_SPEAR,  1.8, 5.0, 115, 110,  2,    0,   0,    2, 2, 3 },
    };
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++) if ((int)W[i].kind == kind) return &W[i];
    return NULL;
}

int item_is_weapon(int kind) { return weapon_find(kind) != NULL; }

double weapon_defense_left(int kind, double defense)
{
    const weapon_info *w = weapon_find(kind);
    return w ? defense * (1.0 - w->pierce_pct / 100.0) : defense;
}

/* ---- ricette ---- */
int recipe_cost_for(item_kind k, material m, recipe_cost *o)
{
    memset(o, 0, sizeof *o);
    int metal = m >= MAT_COPPER && m <= MAT_PRECIOUS_STEEL;
    if (k == IT_BAG) {
        if (m != MAT_LEATHER) return -1;
        o->leather = 3;
        return 0;
    }
    if (m == MAT_LEATHER) {
        /* set di cuoio (armatura leggera): pezzi di cuoio cuciti con strisce. Quantita' PLACEHOLDER: la specifica
         * prevede l'armatura leggera (pesi in armor_weight) ma non la ricetta. Niente armi ne' scudi di cuoio. */
        switch (k) {
        case IT_HELM:      o->leather = 2; o->strips = 1; return 0;
        case IT_CHEST:     o->leather = 4; o->strips = 2; return 0;
        case IT_PANTS:     o->leather = 3; o->strips = 2; return 0;
        case IT_BOOTS:     o->leather = 2; o->strips = 2; return 0;
        case IT_GLOVES:    o->leather = 1; o->strips = 2; return 0;
        case IT_PAULDRONS: o->leather = 2; o->strips = 1; return 0;
        default:           return -1;
        }
    }
    if (!metal) return -1;
    const weapon_info *w = weapon_find(k);
    if (w) {                                       /* argento, oro, acciaio prezioso: non definite */
        if (m == MAT_SILVER || m == MAT_GOLD || m == MAT_PRECIOUS_STEEL) return -1;
        o->ingots = w->ingots; o->strips = w->strips; o->planks = w->planks;
        if (m == MAT_WHITE_STEEL) o->silver_ingots = w->ingots;      /* acciaio e argento in parti uguali */
        return 0;
    }
    switch (k) {
    case IT_SHIELD:  o->planks = SHIELD_PLANKS; o->ingots = 3; return 0;
    case IT_GLOVES: case IT_BOOTS: case IT_PAULDRONS: o->ingots = 3; return 0;
    case IT_CHEST: case IT_PANTS: o->ingots = 5; return 0;
    case IT_HELM: o->ingots = 4; return 0;
    default: return -1;
    }
}

equip_slot item_equip_slot(item_kind k)
{
    switch (k) {
    case IT_HELM: return EQ_HELM;       case IT_CHEST: return EQ_CHEST;     case IT_PANTS: return EQ_PANTS;
    case IT_BOOTS: return EQ_BOOTS;     case IT_GLOVES: return EQ_GLOVES;   case IT_PAULDRONS: return EQ_PAULDRONS;
    case IT_SHIELD: return EQ_SHIELD;
    case IT_SWORD: case IT_AXE: case IT_MACE: case IT_DAGGER: case IT_SPEAR: return EQ_WEAPON;
    default: return EQ_NONE;
    }
}

const char *equip_slot_name(equip_slot e)
{
    static const char *N[EQ_COUNT] = { "helm", "chest", "pants", "boots", "gloves", "pauldrons", "shield", "weapon" };
    return e >= 0 && e < EQ_COUNT ? N[e] : "";
}

double item_weight(item_kind k, material m)
{
    armor_class c = m == MAT_LEATHER ? ARM_LIGHT : ARM_HEAVY;
    switch (k) {
    case IT_HELM:      return armor_weight(c, PIECE_HELM);
    case IT_CHEST:     return armor_weight(c, PIECE_CHEST);
    case IT_BOOTS: case IT_PANTS: return armor_weight(c, PIECE_BOOTS);
    case IT_GLOVES:    return armor_weight(c, PIECE_GLOVES);
    case IT_PAULDRONS: return armor_weight(c, PIECE_PAULDRONS);
    case IT_SHIELD:    return 6;
    default:           return item_is_weapon(k) ? weapon_find(k)->weight : 0;
    }
}

int shield_allowed_with(item_kind weapon) { return weapon == IT_SWORD || weapon == IT_DAGGER || weapon == IT_SPEAR; }

int item_max_level(item_kind k) { return k == IT_BAG ? BAG_MAX_LEVEL : 5; }

fuse_result item_fuse(const item *a, const item *b, int at_workbench, inventory *inv, item *out)
{
    if (!at_workbench) return FUSE_NO_WORKBENCH;
    if (a->kind != b->kind || a->mat != b->mat || a->level != b->level) return FUSE_NOT_TWINS;
    if (a->level >= item_max_level(a->kind) || a->level < 1) return FUSE_MAX_LEVEL;

    /* le armi no: per la spada la specifica chiede solo il gemello */
    int needs_materials = a->kind == IT_SHIELD || a->kind == IT_CHEST || a->kind == IT_PANTS ||
                          a->kind == IT_HELM || a->kind == IT_GLOVES || a->kind == IT_BOOTS || a->kind == IT_PAULDRONS;
    if (needs_materials) {
        recipe_cost c;
        if (recipe_cost_for(a->kind, a->mat, &c) != 0) return FUSE_NO_RECIPE;
        if (inv->ingots < c.ingots || inv->silver_ingots < c.silver_ingots || inv->strips < c.strips ||
            inv->planks < c.planks || inv->leather < c.leather)
            return FUSE_MISSING_MATERIALS;
        inv->ingots -= c.ingots; inv->silver_ingots -= c.silver_ingots; inv->strips -= c.strips;
        inv->planks -= c.planks; inv->leather -= c.leather;
    }
    *out = *a;
    out->level = a->level + 1;
    return FUSE_OK;
}

/* ---- gemme ---- */
int gem_slots(material m, int level)
{
    if (level < 1) level = 1;
    if (level > 5) level = 5;
    switch (m) {
    case MAT_WHITE_STEEL:    return 1 + (level - 1);
    case MAT_PRECIOUS_STEEL: return 2 + 2 * (level - 1);
    default:                 return level - 1;
    }
}

const gem_info *gem_list(int *count)
{
    static const gem_info G[] = {
        { "quartz", GEM_COMMON, 1 },   { "amber", GEM_COMMON, 5 },
        { "onyx", GEM_COMMON, 2 },     { "riverstone", GEM_COMMON, 1 },
        { "ruby", GEM_UNCOMMON, 3 },   { "beryl", GEM_UNCOMMON, 3 }, { "fine_quartz", GEM_UNCOMMON, 3 },
        { "diamond", GEM_RARE, 5 },    { "star_ruby", GEM_RARE, 4 }, { "emerald", GEM_RARE, 4 },
    };
    if (count) *count = (int)(sizeof G / sizeof G[0]);
    return G;
}

const gem_info *gem_find(const char *name)
{
    int n;
    const gem_info *g = gem_list(&n);
    for (int i = 0; i < n; i++) if (strcmp(g[i].name, name) == 0) return &g[i];
    return NULL;
}

int item_stone_slots(item_kind k, material m, int level)
{
    if (k == IT_BAG) return bag_stone_slots(level);
    return gem_slots(m, level);
}

const composite_gem *composite_gems(int *count)
{
    static const composite_gem G[] = {
        { "a tre", 3, 50, 3, 1 }, { "a quattro", 4, 75, 4, 1 }, { "pentagemma", 5, 110, 5, 1 },
        { "esagemma", 6, 150, 6, 1 }, { "octagemma", 8, 200, 8, 1 }, { "rosa", 15, 250, 15, 5 },
    };
    if (count) *count = (int)(sizeof G / sizeof G[0]);
    return G;
}

const composite_gem *composite_for(int n_gems)
{
    int n;
    const composite_gem *g = composite_gems(&n);
    for (int i = 0; i < n; i++) if (g[i].rare_gems == n_gems) return &g[i];
    return NULL;
}

double composite_bonus_pct(int n_gems)
{
    const composite_gem *g = composite_for(n_gems);
    return g ? g->stat_base + g->stat_bonus : 0;
}

double item_attack(item_kind k, int level) { return item_is_weapon(k) ? weapon_find(k)->attack * level : 0; }

double item_defense(item_kind k, material m, int level)
{
    if (item_is_weapon(k) || k == IT_BAG) return 0;
    return item_weight(k, m) * level / 2.0;
}

double item_stat_mult(double gems_pct, double strength_surplus_pct) { return 1.0 + (gems_pct + strength_surplus_pct) / 100.0; }

double armor_reduce(double damage, double defense) { return defense > 0 ? damage * 100.0 / (100.0 + defense) : damage; }

const char *rare_gem_source(const char *rare)
{
    static const char *MAP[][2] = { { "diamond", "fine_quartz" }, { "star_ruby", "ruby" }, { "emerald", "beryl" } };
    for (size_t i = 0; i < sizeof MAP / sizeof MAP[0]; i++) if (strcmp(MAP[i][0], rare) == 0) return MAP[i][1];
    return NULL;
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

int composite_config(const char *const *gems, int n, char *out, int out_size)
{
    const char *v[32];
    if (n < 1 || n > 32) return -1;
    for (int i = 0; i < n; i++) {
        const gem_info *g = gem_find(gems[i]);
        if (!g || g->rarity != GEM_RARE) return -1;
        v[i] = g->name;
    }
    qsort(v, (size_t)n, sizeof v[0], cmp_str);
    int len = 0;
    out[0] = 0;
    for (int i = 0; i < n; i++) {
        int w = snprintf(out + len, (size_t)(out_size - len), "%s%s", i ? "," : "", v[i]);
        if (w < 0 || w >= out_size - len) return -2;
        len += w;
    }
    return n;
}

int name_offensive(const char *name)
{
    /* Elenco minimo (italiano e inglese), da estendere in configurazione se servira'. */
    static const char *BAD[] = {
        "cazz", "merd", "stronz", "puttan", "troia", "vaffanc", "fanculo", "coglion", "minchi", "frocio", "negro",
        "bastard", "porcodi", "porcamadon", "diocan", "dioporc", "fuck", "shit", "bitch", "cunt", "nigg", "fag",
        "whore", "slut", "nazi", "hitler", "rape", "stupr", "pedof",
    };
    char t[128];
    int n = 0;
    for (const char *p = name; *p && n < (int)sizeof t - 1; p++) {
        char ch = *p;
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        switch (ch) {
        case '0': ch = 'o'; break; case '1': ch = 'i'; break; case '3': ch = 'e'; break;
        case '4': ch = 'a'; break; case '5': ch = 's'; break; case '7': ch = 't'; break;
        case '@': ch = 'a'; break; case '$': ch = 's'; break;
        }
        if (ch < 'a' || ch > 'z') continue;                     /* separatori ignorati: c_a_z_z_o */
        if (n > 0 && t[n - 1] == ch) continue;                  /* lettere ripetute ridotte: caaazzo -> cazo */
        t[n++] = ch;
    }
    t[n] = 0;
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        char b[32];
        int m = 0;
        for (const char *p = BAD[i]; *p; p++) if (m == 0 || b[m - 1] != *p) b[m++] = *p;   /* stessa riduzione */
        b[m] = 0;
        if (strstr(t, b)) return 1;
    }
    return 0;
}

/* ---- borsa ---- */
int bag_slots(int level, int bonus)
{
    if (level < 1) level = 1;
    if (level > BAG_MAX_LEVEL) level = BAG_MAX_LEVEL;
    int s = 5;
    for (int n = 2; n <= level; n++) s += n + bonus;
    return s;
}

double bag_weight_reduction_pct(int level)
{
    if (level <= 5) return 0;
    double r = 0.6;
    for (int n = 6; n < level; n++) r *= 2;
    return r > 100 ? 100 : r;
}

int bag_stone_slots(int level)
{
    return (level >= 10) + (level >= 15) + (level >= 20);
}

static const char *KIND_NAMES[IT_COUNT] = { "sword", "shield", "gloves", "boots", "pauldrons", "chest", "pants", "helm", "bag",
                                              "axe", "mace", "dagger", "spear" };
static const char *MAT_NAMES[MAT_COUNT] = { "copper", "zinc", "lead", "brass", "steel", "silver", "gold",
                                            "white_steel", "precious_steel", "leather" };

const char *item_kind_name(item_kind k) { return k >= 0 && k < IT_COUNT ? KIND_NAMES[k] : ""; }
const char *material_name(material m)   { return m >= 0 && m < MAT_COUNT ? MAT_NAMES[m] : ""; }

int item_kind_parse(const char *s)
{
    for (int i = 0; i < IT_COUNT; i++) if (strcmp(KIND_NAMES[i], s) == 0) return i;
    return -1;
}

int material_parse(const char *s)
{
    for (int i = 0; i < MAT_COUNT; i++) if (strcmp(MAT_NAMES[i], s) == 0) return i;
    return -1;
}

material recipe_ingot_material(item_kind k, material m)
{
    if (item_is_weapon(k) && m == MAT_WHITE_STEEL) return MAT_STEEL;
    return m;
}

/* ---- consumabili, buff e DOT ---- */
const char *buff_stat_name(int stat)
{
    static const char *N[BUFF_COUNT] = { "strength", "agility", "dexterity", "intellect", "luck" };
    return stat >= 0 && stat < BUFF_COUNT ? N[stat] : "";
}

const consumable *consumable_find(const char *item)
{
    static const consumable C[] = {
        /* voce              cura stat           +  durata cura-DOT */
        { "fruit_melo",       5, -1,             0,   0, 0 },
        { "fruit_pomodoro",   3, -1,             0,   0, 0 },
        { "fruit_cocomero",   8, -1,             0,   0, 0 },
        { "fruit_carota",     3, BUFF_AGILITY,   1,  60, 0 },
        { "fruit_cavolo",     3, BUFF_INTELLECT, 1,  60, 0 },
        { "fruit_pannocchia", 4, BUFF_STRENGTH,  1,  60, 0 },
        { "fruit_pino",       2, BUFF_LUCK,      1,  60, 0 },
        { "zuppa",           20, BUFF_STRENGTH,  2, 300, 0 },
        /* cucina (PLACEHOLDER): cura piu' dei frutti crudi e un buff piu' lungo; uno per statistica */
        { "carne_arrosto",   25, BUFF_STRENGTH,  2, 180, 0 },
        { "spiedino",        30, BUFF_AGILITY,   2, 240, 0 },
        { "stufato",         45, BUFF_STRENGTH,  3, 420, 0 },
        { "polenta",         18, BUFF_DEXTERITY, 2, 300, 0 },
        { "torta_mele",      25, BUFF_LUCK,      2, 300, 0 },
        { "macedonia",       15, BUFF_DEXTERITY, 2, 180, 0 },
        { "zuppa_cavolo",    15, BUFF_INTELLECT, 2, 300, 0 },
        { "pigne_tostate",    6, BUFF_LUCK,      1, 300, 0 },
        { "raw_meat",         2, -1,             0,   0, 0 },
        { "pozione_forza",    0, BUFF_STRENGTH,  5, 120, 0 },
        { "pozione_agilita",  0, BUFF_AGILITY,   5, 120, 0 },
        { "antidoto",         0, -1,             0,   0, 1 },
    };
    for (size_t i = 0; i < sizeof C / sizeof C[0]; i++) if (strcmp(C[i].item, item) == 0) return &C[i];
    return NULL;
}

const char *dot_name(int kind)
{
    static const char *N[DOT_COUNT] = { "poison", "bleed", "burn", "frost" };
    return kind >= 0 && kind < DOT_COUNT ? N[kind] : "";
}

double dot_duration_s(double base_s, int intellect)
{
    double d = base_s - 0.3 * (intellect / 6);
    return d < 1.0 ? 1.0 : d;
}

int mob_dot(const char *kind, double *dps, double *base_s)
{
    if (strstr(kind, "ragno") || strstr(kind, "serpente")) { *dps = 1.0; *base_s = 8.0; return DOT_POISON; }
    if (strstr(kind, "orso")) { *dps = 2.0; *base_s = 5.0; return DOT_BLEED; }    /* colpo lacerante */
    return -1;
}

/* ---- combattimento ---- */
weapon_class item_weapon_class(int kind) { return kind == IT_SPEAR ? WC_LONG_MELEE : item_is_weapon(kind) ? WC_CLOSE_MELEE : WC_UNARMED; }

static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

double combat_hit_pct(const stats *att, int skill_level, int target_agility)
{
    derived_stats d;
    stats_derive(att, 100.0, &d);
    return clampd(75.0 + 0.2 * d.dexterity_eff + d.parry_hit_bonus_pct + 0.5 * skill_level - 0.1 * target_agility, 5, 95);
}

double combat_parry_pct(const stats *def, int can_parry)
{
    if (!def || !can_parry) return 0;
    derived_stats d;
    stats_derive(def, 100.0, &d);
    return clampd(5.0 + 0.1 * def->dexterity + d.parry_hit_bonus_pct, 0, 75);
}

double combat_damage(weapon_class wc, const stats *att, double item_attack, int skill_level)
{
    double stat;
    switch (wc) {
    case WC_RANGED: stat = att->dexterity / 5.0; break;
    case WC_UNARMED: stat = (att->strength + att->agility) / 10.0; break;
    default: stat = att->strength / 5.0; break;
    }
    return 5.0 + item_attack + stat + 0.5 * skill_level;
}

double combat_crit_pct(int luck) { return clampd(0.1 * luck, 0, 50); }

combat_result combat_resolve(weapon_class wc, const stats *att, int skill_level, double item_attack,
                             int target_agility, const stats *def, int def_can_parry, const double r[4])
{
    combat_result o = { 0, 0, 0, 0, 0 };
    if (r[0] * 100.0 >= combat_hit_pct(att, skill_level, target_agility)) return o;
    o.hit = 1;
    double dmg = combat_damage(wc, att, item_attack, skill_level);
    if (r[1] * 100.0 < combat_parry_pct(def, def_can_parry)) { o.parried = 1; dmg *= 0.5; }
    if (r[2] * 100.0 < combat_crit_pct(att->luck)) { o.crit = 1; dmg *= 2.0; }
    derived_stats d;
    stats_derive(att, 100.0, &d);
    if (r[3] * 100.0 < d.extra_hit_pct) { o.extra = 1; dmg *= 2.0; }
    o.damage = dmg;
    return o;
}

static const struct { const char *item; int price; } SHOP[] = {
    { "bandage", 5 }, { "rescue_stone", 30 }, { "antidoto", 8 },
};

const char *shop_item(int i) { return i >= 0 && i < (int)(sizeof SHOP / sizeof SHOP[0]) ? SHOP[i].item : NULL; }

int shop_price(const char *item)
{
    for (size_t i = 0; i < sizeof SHOP / sizeof SHOP[0]; i++) if (!strcmp(SHOP[i].item, item)) return SHOP[i].price;
    return -1;
}

int mob_coin_drop(int level) { return level > 0 ? level * 2 : 1; }
