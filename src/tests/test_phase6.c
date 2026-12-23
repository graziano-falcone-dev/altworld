/* test_phase6.c - formule della specifica: statistiche, esperienza, caduta, borsa, ricette, gemme. */
#include <math.h>
#include <stdio.h>
#include "../rules/rules.h"
#include "../rules/life.h"
#include <string.h>

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (riga %d)\n", msg, __LINE__); fails++; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

int main(void)
{
    /* esperienza: livelli 1-10 della specifica */
    static const long XP[] = { 30, 40, 53, 70, 93, 124, 165, 220, 293, 390 };
    for (int i = 0; i < 10; i++) CHECK(skill_cost(i + 1) == XP[i], "tabella esperienza");
    CHECK(skill_cost(0) == 30, "livello 0 = 30 punti");
    int lvl = 0; long pts = 0;
    CHECK(skill_add(&lvl, &pts, 29) == 0 && lvl == 0, "29 punti: ancora livello 0");
    CHECK(skill_add(&lvl, &pts, 1) == 1 && lvl == 1 && pts == 0, "30 punti: livello 1");
    CHECK(skill_add(&lvl, &pts, 30 + 40 + 5) == 2 && lvl == 3 && pts == 5, "salto di piu' livelli");

    /* borsa: slot senza bonus, livelli 1-20 */
    static const int BAG[] = { 5, 7, 10, 14, 19, 25, 32, 40, 49, 59, 70, 82, 95, 109, 124, 140, 157, 175, 194, 214 };
    for (int i = 0; i < 20; i++) CHECK(bag_slots(i + 1, 0) == BAG[i], "slot borsa");
    CHECK(bag_slots(5, 1) == 5 + 3 + 4 + 5 + 6, "bonus a ogni passo");
    CHECK(NEAR(bag_weight_reduction_pct(5), 0) && NEAR(bag_weight_reduction_pct(6), 0.6), "riduzione livello 6");
    CHECK(NEAR(bag_weight_reduction_pct(8), 2.4) && NEAR(bag_weight_reduction_pct(20), 100), "raddoppio e tetto 100%");
    CHECK(bag_stone_slots(9) == 0 && bag_stone_slots(10) == 1 && bag_stone_slots(20) == 3, "slot pietre");

    /* caduta: tabella 1..5 m (agilita' 0) e tetto */
    CHECK(fall_damage_pct(1, 0) == 10 && fall_damage_pct(2, 0) == 20 && fall_damage_pct(3, 0) == 30, "caduta 1-3 m");
    CHECK(fall_damage_pct(4, 0) == 60 && fall_damage_pct(5, 0) == 100 && fall_damage_pct(9, 0) == 100, "caduta 4-5 m e tetto");

    /* armature */
    CHECK(armor_weight(ARM_LIGHT, PIECE_HELM) == 2 && armor_weight(ARM_HEAVY, PIECE_CHEST) == 10, "pesi elmo/corazza");
    CHECK(armor_weight(ARM_HYBRID, PIECE_BOOTS) == 3 && armor_weight(ARM_HEAVY, PIECE_PAULDRONS) == 6, "pesi altri pezzi");

    /* statistiche derivate */
    stats s = { .strength = 60, .agility = 90, .dexterity = 100, .intellect = 24, .luck = 0 };
    derived_stats d;
    stats_derive(&s, 100.0, &d);
    CHECK(NEAR(d.dexterity_eff, 103.0), "90 agilita' = +3% destrezza");
    CHECK(NEAR(d.vitality, 100.0 * (1 + 0.18 + 0.048 + 0.19)), "vitalita'");
    CHECK(NEAR(d.stamina_regen_mult, 1 + 0.003 * 174), "rigenerazione stamina");
    CHECK(NEAR(d.extra_hit_pct, 1.8) && NEAR(d.parry_hit_bonus_pct, 0.8) && NEAR(d.dot_reduction_s, 1.2), "agilita'/intelletto");
    CHECK(NEAR(d.move_speed_pct, 9.0), "90 agilita' = +9% velocita'");
    stats_derive(&(stats){ .agility = 5000 }, 100.0, &d);
    CHECK(NEAR(d.move_speed_pct, 60.0), "velocita' al massimo +60%");
    CHECK(NEAR(strength_surplus_bonus_pct(60, 40), 1.0) && NEAR(strength_surplus_bonus_pct(30, 40), 0), "forza vs peso");

    /* ricette di livello 1 */
    recipe_cost c;
    CHECK(recipe_cost_for(IT_SWORD, MAT_COPPER, &c) == 0 && c.ingots == 5 && c.strips == 5, "spada rame");
    CHECK(recipe_cost_for(IT_SWORD, MAT_WHITE_STEEL, &c) == 0 && c.ingots == 5 && c.silver_ingots == 5 && c.strips == 5, "spada acciaio bianco");
    CHECK(recipe_cost_for(IT_SWORD, MAT_PRECIOUS_STEEL, &c) == -1, "spada acciaio prezioso non definita");
    CHECK(recipe_cost_for(IT_GLOVES, MAT_STEEL, &c) == 0 && c.ingots == 3, "guanti");
    CHECK(recipe_cost_for(IT_CHEST, MAT_STEEL, &c) == 0 && c.ingots == 5, "corazza");
    CHECK(recipe_cost_for(IT_HELM, MAT_STEEL, &c) == 0 && c.ingots == 4, "elmo");
    CHECK(recipe_cost_for(IT_BAG, MAT_LEATHER, &c) == 0 && c.leather == 3, "borsa");
    {
        const refine_recipe *st = refine_find("stufato");
        const consumable *cs = consumable_find("stufato");
        CHECK(st && !strcmp(st->in1, "raw_meat") && !strcmp(st->station, "fuoco") && cs && cs->heal > 20 && cs->stat >= 0,
              "cucina: lo stufato si fa con la carne al fuoco, cura e potenzia");
    }
    CHECK(recipe_cost_for(IT_CHEST, MAT_LEATHER, &c) == 0 && c.leather == 4 && c.strips == 2 && c.ingots == 0,
          "corazza di cuoio");
    CHECK(recipe_cost_for(IT_SWORD, MAT_LEATHER, &c) == -1 && recipe_cost_for(IT_SHIELD, MAT_LEATHER, &c) == -1,
          "niente spada o scudo di cuoio");

    /* fusione */
    item a = { IT_SWORD, MAT_COPPER, 1 }, b = a, o;
    inventory inv = { 0 };
    CHECK(item_fuse(&a, &b, 0, &inv, &o) == FUSE_NO_WORKBENCH, "serve il banco di lavoro");
    CHECK(item_fuse(&a, &b, 1, &inv, &o) == FUSE_OK && o.level == 2, "rame 1 + rame 1 = rame 2");
    item z = { IT_SWORD, MAT_ZINC, 1 };
    CHECK(item_fuse(&a, &z, 1, &inv, &o) == FUSE_NOT_TWINS, "materiali diversi");
    item top = { IT_SWORD, MAT_COPPER, 5 };
    CHECK(item_fuse(&top, &top, 1, &inv, &o) == FUSE_MAX_LEVEL, "livello 5 e' il massimo");
    item sh = { IT_SHIELD, MAT_STEEL, 1 };
    CHECK(item_fuse(&sh, &sh, 1, &inv, &o) == FUSE_MISSING_MATERIALS, "scudo: servono i materiali");
    inv.ingots = 3; inv.planks = SHIELD_PLANKS;
    CHECK(item_fuse(&sh, &sh, 1, &inv, &o) == FUSE_OK && o.level == 2 && inv.ingots == 0, "scudo consuma i materiali");

    /* gemme */
    CHECK(recipe_cost_for(IT_SPEAR, MAT_STEEL, &c) == 0 && c.ingots == 2 && c.planks == 3 && c.strips == 2, "ricetta lancia");
    CHECK(recipe_cost_for(IT_AXE, MAT_WHITE_STEEL, &c) == 0 && c.ingots == 3 && c.silver_ingots == 3 &&
          recipe_ingot_material(IT_AXE, MAT_WHITE_STEEL) == MAT_STEEL, "ascia di acciaio bianco");
    CHECK(recipe_cost_for(IT_MACE, MAT_GOLD, &c) == -1 && recipe_cost_for(IT_DAGGER, MAT_LEATHER, &c) == -1, "armi non definite");
    CHECK(shield_allowed_with(IT_SPEAR) && shield_allowed_with(IT_DAGGER) && !shield_allowed_with(IT_AXE) &&
          !shield_allowed_with(IT_MACE), "scudo solo con spada, pugnale e lancia");
    CHECK(item_weapon_class(IT_SPEAR) == WC_LONG_MELEE && item_weapon_class(IT_MACE) == WC_CLOSE_MELEE &&
          item_weapon_class(-1) == WC_UNARMED, "categorie delle armi");
    CHECK(weapon_defense_left(IT_MACE, 20) == 10 && weapon_defense_left(IT_SWORD, 20) == 20 && !weapon_find(IT_SHIELD), "mazza");
    CHECK(gem_slots(MAT_COPPER, 1) == 0 && gem_slots(MAT_STEEL, 5) == 4, "slot materiali comuni");
    CHECK(gem_slots(MAT_WHITE_STEEL, 1) == 1 && gem_slots(MAT_WHITE_STEEL, 5) == 5, "slot acciaio bianco");
    CHECK(gem_slots(MAT_PRECIOUS_STEEL, 1) == 2 && gem_slots(MAT_PRECIOUS_STEEL, 5) == 10, "slot acciaio prezioso");
    CHECK(NEAR(gem_find("quartz")->bonus_pct, 1) && NEAR(gem_find("amber")->bonus_pct, 5), "quarzo +1%, ambra +5%");
    CHECK(NEAR(composite_bonus_pct(3), 4) && NEAR(composite_bonus_pct(15), 20) && composite_bonus_pct(7) == 0, "composte in %");
    CHECK(NEAR(item_attack(IT_SWORD, 3), 6) && item_attack(IT_HELM, 3) == 0, "attacco della spada");
    CHECK(NEAR(item_defense(IT_CHEST, MAT_STEEL, 2), 10) && item_defense(IT_SWORD, MAT_STEEL, 2) == 0, "difesa: peso x livello / 2");
    CHECK(NEAR(item_stat_mult(5, 1), 1.06) && NEAR(armor_reduce(100, 100), 50) && armor_reduce(10, 0) == 10, "gemme e difesa");

    /* combattimento (formule PLACEHOLDER) */
    {
        stats a = { 10, 10, 10, 10, 10 }, top = { 900, 900, 900, 900, 900 };
        CHECK(item_weapon_class(IT_SWORD) == WC_CLOSE_MELEE && item_weapon_class(-1) == WC_UNARMED, "categorie");
        double h = combat_hit_pct(&a, 0, 10);
        CHECK(h > 75 && h < 80 && combat_hit_pct(&top, 100, 0) == 95 && combat_hit_pct(&a, 0, 2000) == 5, "colpo a segno 5-95%");
        CHECK(combat_parry_pct(&a, 0) == 0 && combat_parry_pct(&a, 1) >= 6 && combat_parry_pct(&top, 1) == 75, "parata");
        CHECK(NEAR(combat_damage(WC_UNARMED, &a, 0, 0), 7) && NEAR(combat_damage(WC_CLOSE_MELEE, &a, 4, 2), 12) &&
              NEAR(combat_damage(WC_RANGED, &a, 0, 0), 7), "danno per categoria");
        CHECK(combat_crit_pct(10) == 1 && combat_crit_pct(1000) == 50, "critico dalla fortuna");
        double sure[4] = { 0, 0.99, 0.99, 0.99 }, miss[4] = { 0.99, 0, 0, 0 }, all[4] = { 0, 0, 0, 0 };
        combat_result r = combat_resolve(WC_UNARMED, &a, 0, 0, 10, &a, 1, sure);
        CHECK(r.hit && !r.parried && !r.crit && NEAR(r.damage, 7), "colpo pulito");
        CHECK(!combat_resolve(WC_UNARMED, &a, 0, 0, 10, &a, 1, miss).hit, "colpo mancato");
        r = combat_resolve(WC_UNARMED, &a, 0, 0, 10, &a, 1, all);
        CHECK(r.parried && r.crit && NEAR(r.damage, 7 * 0.5 * 2 * (r.extra ? 2 : 1)), "parata e critico");
        CHECK(!combat_resolve(WC_UNARMED, &a, 0, 0, 10, NULL, 1, all).parried, "senza statistiche niente parata");
    }
    CHECK(NEAR(gem_find("diamond")->bonus_pct, 5) && gem_find("diamond")->rarity == GEM_RARE && !gem_find("vetro"), "diamante +5%");
    CHECK(item_stone_slots(IT_BAG, MAT_LEATHER, 15) == 2 && item_stone_slots(IT_SWORD, MAT_COPPER, 3) == 2, "slot pietre per oggetto");
    CHECK(item_max_level(IT_BAG) == 20 && item_max_level(IT_SWORD) == 5, "livello massimo");
    int n;
    const composite_gem *g = composite_gems(&n);
    CHECK(n == 6 && g[5].rare_gems == 15 && g[5].jeweler_level == 250 && g[5].stat_base == 15 && g[5].stat_bonus == 5, "rosa");

    printf(fails ? "fase 6: %d FALLITI\n" : "fase 6: OK\n", fails);
    return fails != 0;
}
