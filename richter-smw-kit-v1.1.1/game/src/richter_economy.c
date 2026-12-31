#ifdef RICHTER_PORT
/* richter_economy.c - SotN Richter economy model for the SMW port.
 *
 * Integer-only, no C library calls.  The two data tables marked
 * "@derived:" are re-parsed and diffed against loot_table.json and
 * subweapons.json by gen/economy/verify.py; edit the JSON first, then
 * mirror the values here and re-run the verifier.
 */

#include "richter_economy.h"

/* ------------------------------------------------------------------ loot */
/* The required four-class model.  Sum = 100.
 * Class weights come from DESIGN_translation.md section 2.2; gold 15 is the
 * folded residual 10 buff + 4 seal + 1 junk (see ECONOMY.md open question 4). */
/* @derived:loot-classes begin */
const uint16_t rich_loot_class_weight[RICH_LOOT_CLASS_COUNT] = {
    20, /* subweapon */
    25, /* consumable */
    40, /* heart */
    15  /* gold-equivalent */
};
/* @derived:loot-classes end */

const char *const rich_loot_class_names[RICH_LOOT_CLASS_COUNT] = {
    "subweapon", "consumable", "heart", "gold"
};

/* Every outcome: cls, weight, item, heart_mode, hearts, dup_hearts, hp, gold.
 * Subweapon ids 14..22 are the pack's prize ids; 64..71 are economy-local
 * ids because the pack has no heart/potion/gold entity.  Subweapon duplicate
 * => +5 hearts is engine.js:3857 collectPrize.  Per-outcome weights are
 * design tuning, not extracted disc values. */
/* @derived:loot-outcomes begin */
const RichLootOutcome rich_loot_outcomes[RICH_LOOT_OUTCOME_COUNT] = {
    /* cls weight item mode hearts dup hp gold */
    { 0,  4, 14, 0, 0,  5,  0,  0 }, /* dagger */
    { 0,  3, 15, 0, 0,  5,  0,  0 }, /* axe */
    { 0,  3, 17, 0, 0,  5,  0,  0 }, /* holy_water */
    { 0,  2, 16, 0, 0,  5,  0,  0 }, /* cross */
    { 0,  2, 20, 0, 0,  5,  0,  0 }, /* rebound_stone */
    { 0,  2, 21, 0, 0,  5,  0,  0 }, /* vibhuti */
    { 0,  2, 19, 0, 0,  5,  0,  0 }, /* bible */
    { 0,  1, 18, 0, 0,  5,  0,  0 }, /* stopwatch */
    { 0,  1, 22, 0, 0,  5,  0,  0 }, /* agunea */
    { 1, 12, 66, 0, 0,  0, 10,  0 }, /* potion: heal 10 HP (DESIGN 2.3) */
    { 1,  6, 67, 0, 0,  0, 25,  0 }, /* high potion: heal 25 HP (DESIGN 2.2) */
    { 1,  4, 68, 1, 99, 0,  0,  0 }, /* heart refresh: refill to cap (DESIGN 2.2) */
    { 1,  3, 69, 0, 0,  0, 50,  0 }, /* turkey: heal 50 HP (design-tuning, unverified) */
    { 2, 32, 64, 0, 1,  0,  0,  0 }, /* small heart +1 */
    { 2,  8, 65, 0, 5,  0,  0,  0 }, /* large heart +5 */
    { 3, 11, 70, 0, 0,  0,  0, 10 }, /* gold small (design-tuning) */
    { 3,  4, 71, 0, 0,  0,  0, 50 }  /* gold large (design-tuning) */
};
/* @derived:loot-outcomes end */

/* --------------------------------------------------------- subweapon costs */
/* Derived from out/session19/data/subweapons.json: normal cost is row[i][1],
 * crash row is row[i][10], crash cost is row[crash_row][1].  Row 0 (none)
 * and every crash row 10/29/30 carry the extractor's 30000 sentinel. */
/* @derived:cost-table begin */
const RichCostRow rich_cost_table[RICH_SUBWEAPON_COUNT] = {
    { "none",          30000, 15,    15 },
    { "dagger",            1, 21,    10 },
    { "axe",               1, 20,    10 },
    { "holy_water",        1, 16,    15 },
    { "cross",             1, 12,    20 },
    { "bible",             5, 26,    15 },
    { "stopwatch",        10, 27,    20 },
    { "rebound_stone",     1, 25,    10 },
    { "vibhuti",           1, 24,    10 },
    { "agunea",           10, 28,    20 }
};
/* @derived:cost-table end */

/* ------------------------------------------------------------- hearts/HP */
uint8_t rich_hearts_add(uint8_t hearts, uint16_t pickups)
{
    uint32_t sum = (uint32_t)hearts + (uint32_t)pickups;

    if (hearts > RICH_HEART_CAP) {
        return RICH_HEART_CAP;
    }
    if (sum > RICH_HEART_CAP) {
        return RICH_HEART_CAP;
    }
    return (uint8_t)sum;
}

int rich_spend(uint8_t *hearts, uint8_t cost)
{
    if (hearts == 0) {
        return 0;
    }
    if (*hearts < cost) {
        return 0;
    }
    *hearts = (uint8_t)(*hearts - cost);
    return 1;
}

int rich_hp_damage(int hp, int dmg)
{
    if (hp < 0) {
        hp = 0;
    }
    if (hp > RICH_HP_MAX) {
        hp = RICH_HP_MAX;
    }
    if (dmg <= 0) {
        return hp;
    }
    if (dmg >= hp) {
        return 0;
    }
    return hp - dmg;
}

int rich_hp_heal(int hp, int amount)
{
    if (hp < 0) {
        hp = 0;
    }
    if (hp > RICH_HP_MAX) {
        hp = RICH_HP_MAX;
    }
    if (amount <= 0) {
        return hp;
    }
    if (amount >= RICH_HP_MAX - hp) {
        return RICH_HP_MAX;
    }
    return hp + amount;
}

/* ------------------------------------------------------------------- rng */
uint32_t rich_rng_next(uint32_t *state)
{
    uint32_t x;

    if (state == 0) {
        return 0;
    }
    x = *state;
    if (x == 0u) {
        x = RICH_LOOT_SEED_DEFAULT;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

uint8_t rich_loot_roll(uint32_t *rng)
{
    uint32_t roll;
    uint16_t acc;
    uint8_t cls;
    uint8_t i;

    if (rng == 0) {
        return RICH_ITEM_NONE;
    }

    /* Class: uniform 0..99 over the four class weights. */
    roll = rich_rng_next(rng) % 100u;
    acc = 0;
    cls = RICH_LOOT_CLASS_NONE;
    for (i = 0; i < RICH_LOOT_CLASS_COUNT; i++) {
        acc = (uint16_t)(acc + rich_loot_class_weight[i]);
        if (roll < acc) {
            cls = i;
            break;
        }
    }
    if (cls >= RICH_LOOT_CLASS_COUNT) {
        return RICH_ITEM_NONE;
    }
    if (rich_loot_class_weight[cls] == 0) {
        return RICH_ITEM_NONE;
    }

    /* Outcome inside the class: uniform 0..class_weight-1. */
    roll = rich_rng_next(rng) % rich_loot_class_weight[cls];
    acc = 0;
    for (i = 0; i < RICH_LOOT_OUTCOME_COUNT; i++) {
        if (rich_loot_outcomes[i].cls != cls) {
            continue;
        }
        acc = (uint16_t)(acc + rich_loot_outcomes[i].weight);
        if (roll < acc) {
            return rich_loot_outcomes[i].item;
        }
    }
    return RICH_ITEM_NONE;
}

uint8_t rich_loot_class_of(uint8_t item)
{
    uint8_t i;

    if (item == RICH_ITEM_NONE) {
        return RICH_LOOT_CLASS_NONE;
    }
    for (i = 0; i < RICH_LOOT_OUTCOME_COUNT; i++) {
        if (rich_loot_outcomes[i].item == item) {
            return rich_loot_outcomes[i].cls;
        }
    }
    return RICH_LOOT_CLASS_NONE;
}

uint8_t rich_coin_is_heart(void)
{
    return RICH_COIN_HEARTS;
}

#endif /* RICHTER_PORT */
