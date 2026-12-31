/* richter_economy.h - SotN Richter economy model for the SMW port.
 *
 * Package: economy.  Integer-only C99; no allocation, no I/O, no floats.
 * The implementation includes no C library at all.
 *
 * Sources (read-only):
 *   out/session19/data/subweapons.json        heart costs (normal + crash)
 *   out/session19/data/assets.json            prize_item14..22 exist; no heart,
 *                                             heal or gold art exists in the pack
 *   hud-demo/runtime/engine.js                ITEM_TO_PLW / PLW_TO_ITEM,
 *                                             duplicate subweapon => +5 hearts
 *   DESIGN_translation.md                     coins->hearts, loot classes,
 *                                             HP replaces the powerup ladder
 *   Agentic Chat/brief.md:44                  HP 50 start / 540 cap
 *   STATE_REVIEW.md:54                        99-heart cap, HP gauge HUD
 *
 * Conventions
 *   hearts : ammo, 0..RICH_HEART_CAP (99).  One coin is one heart.
 *   hp     : life, 0..RICH_HP_MAX (540), start RICH_HP_START (50).
 *   gold   : score-slot shop currency, deliberately absent from the Richter
 *            HUD (DESIGN_translation.md section 1).  Amounts are design
 *            tuning, not extracted disc values.
 *   item   : 14..22 keep the pack's own prize ids (engine.js ITEM_TO_PLW and
 *            assets/subweapon_sprites/prize_itemNN.png).  64..71 are
 *            economy-local ids: the pack has no heart, potion or gold entity,
 *            so integration must supply art/behaviour for those.
 */
#ifndef RICHTER_ECONOMY_H
#define RICHTER_ECONOMY_H

#include <stdint.h>

/* SotN Richter heart hard cap.  Sources: brief.md:45 ("hard cap 99"),
 * STATE_REVIEW.md:54, engine.js:662 INITIAL_HEARTS.  Not a max-hearts
 * upgrade: save rooms and Heart Vessels never raise it. */
#define RICH_HEART_CAP 99
#define RICH_COIN_HEARTS 1

/* HP: package docs (Agentic Chat/brief.md:44) state "Richter starts 50 HP,
 * +10 per Life Max Up, 540 cap".  The session19 pack has no HP runtime state
 * (hud-demo always draws a full gauge), so 50/540 is DOCS-GROUNDED but not
 * extraction-verified.  Both are overridable parameters: build with
 * -DRICH_HP_MAX=... -DRICH_HP_START=... once the disc value is confirmed.
 * RICH_HP_MAX is the clamp used by rich_hp_damage/rich_hp_heal. */
#ifndef RICH_HP_MAX
#define RICH_HP_MAX 540
#endif
#ifndef RICH_HP_START
#define RICH_HP_START 50
#endif

/* subweapons.json uses 30000 as the "disabled / not a real cost" sentinel
 * (it is the extractor's value for rows 0, 10, 29 and 30). */
#define RICH_COST_DISABLED 30000

/* Fixed seed for the package's xorshift32.  No disc RNG stream is reproduced
 * here; a per-level/per-checkpoint seed is an integration choice
 * (DESIGN_translation.md section 7 question 5).  Must be non-zero. */
#define RICH_LOOT_SEED_DEFAULT 0x5EED1234u

#define RICH_LOOT_CLASS_COUNT 4
#define RICH_LOOT_OUTCOME_COUNT 17
#define RICH_SUBWEAPON_COUNT 10
#define RICH_LOOT_CLASS_NONE 0xFF

/* Loot classes.  The required four-class model; weights are percentages and
 * sum to 100.  DESIGN_translation.md section 2.2 has six buckets: heart 40,
 * consumable 25, subweapon 20, buff 10, seal 4, junk 1.  Buff/seal/junk do
 * not exist in this four-class deliverable, so their 15 points are carried
 * by the gold-equivalent class (open question O4 in ECONOMY.md). */
#define RICH_LOOT_SUBWEAPON 0
#define RICH_LOOT_CONSUMABLE 1
#define RICH_LOOT_HEART 2
#define RICH_LOOT_GOLD 3

/* Heart-effect operation for a loot outcome. */
#define RICH_HEART_ADD 0
#define RICH_HEART_SET 1

/* Economy-local item ids (no pack art yet). */
#define RICH_ITEM_NONE 0
#define RICH_ITEM_SMALL_HEART 64
#define RICH_ITEM_LARGE_HEART 65
#define RICH_ITEM_POTION 66
#define RICH_ITEM_HIGH_POTION 67
#define RICH_ITEM_HEART_REFRESH 68
#define RICH_ITEM_TURKEY 69
#define RICH_ITEM_GOLD_SMALL 70
#define RICH_ITEM_GOLD_LARGE 71

/* Pack prize ids, preserved exactly (engine.js:654 ITEM_TO_PLW). */
#define RICH_ITEM_DAGGER 14
#define RICH_ITEM_AXE 15
#define RICH_ITEM_CROSS 16
#define RICH_ITEM_HOLY_WATER 17
#define RICH_ITEM_STOPWATCH 18
#define RICH_ITEM_BIBLE 19
#define RICH_ITEM_REBOUND_STONE 20
#define RICH_ITEM_VIBHUTI 21
#define RICH_ITEM_AGUNEA 22

typedef struct {
    uint8_t cls;        /* RICH_LOOT_* */
    uint8_t weight;     /* within-class weight; class sums are the class weights */
    uint8_t item;       /* prize id (14..22) or economy-local id (64..71) */
    uint8_t heart_mode; /* RICH_HEART_ADD or RICH_HEART_SET */
    int16_t hearts;     /* heart effect value, interpreted by heart_mode */
    int16_t dup_hearts; /* extra hearts when a subweapon is already owned */
    int16_t hp;         /* HP healed, 0 = none */
    int16_t gold;       /* score-slot gold gained, 0 = none */
} RichLootOutcome;

typedef struct {
    const char *name;      /* engine.js SUBWEAPON_NAMES[0..9] */
    uint16_t normal_cost;  /* subweapons.json row[i][1] */
    uint8_t crash_row;     /* subweapons.json row[i][10] */
    uint16_t crash_cost;   /* subweapons.json row[crash_row][1] */
} RichCostRow;

extern const uint16_t rich_loot_class_weight[RICH_LOOT_CLASS_COUNT];
extern const RichLootOutcome rich_loot_outcomes[RICH_LOOT_OUTCOME_COUNT];
extern const RichCostRow rich_cost_table[RICH_SUBWEAPON_COUNT];
extern const char *const rich_loot_class_names[RICH_LOOT_CLASS_COUNT];

/* Add pickups (a small heart = 1, a large heart = 5) to hearts, saturating at
 * RICH_HEART_CAP.  Inputs above the cap are sanitised to the cap.  Never
 * wraps, including on 99 + 65535. */
uint8_t rich_hearts_add(uint8_t hearts, uint16_t pickups);

/* Spend hearts.  Returns 1 and writes the remainder on success; returns 0 and
 * leaves *hearts untouched when unaffordable (or hearts is NULL).  A cost of
 * 0 always succeeds.  Callers should reject RICH_COST_DISABLED before
 * narrowing it to uint8_t. */
int rich_spend(uint8_t *hearts, uint8_t cost);

/* HP damage: clamps the result to 0, never heals on a negative dmg, and
 * sanitises an out-of-range input hp into 0..RICH_HP_MAX first. */
int rich_hp_damage(int hp, int dmg);

/* HP healing helper for potions/save rooms: clamps to 0..RICH_HP_MAX. */
int rich_hp_heal(int hp, int amount);

/* xorshift32 (Marsaglia 13/17/5).  A zero state is replaced by
 * RICH_LOOT_SEED_DEFAULT.  Identical seeds produce identical streams. */
uint32_t rich_rng_next(uint32_t *state);

/* One loot roll: class first (draw % 100 over class weights), then an outcome
 * inside that class (draw % class_weight).  Returns an item id from
 * rich_loot_outcomes[], or RICH_ITEM_NONE if rng is NULL / weights are bad.
 * Exactly two 32-bit draws are consumed per call. */
uint8_t rich_loot_roll(uint32_t *rng);

/* Class of an item id, or RICH_LOOT_CLASS_NONE if it is not in the table. */
uint8_t rich_loot_class_of(uint8_t item);

/* Documented coin mapping: 1 coin = 1 heart.  Returns 1 so the caller can
 * branch explicitly instead of hard-coding the rule twice. */
uint8_t rich_coin_is_heart(void);

#endif /* RICHTER_ECONOMY_H */
