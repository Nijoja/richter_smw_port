/* rich_agunea_game.h - W4 Agunea gameplay core (normal shot, crash circle,
 * crash bolts and hit bolts), tick-exact to hud-demo/runtime/engine.js.
 *
 * Pure state machine: no SMW globals, no OAM/VRAM, no I/O.  The caller
 * (rich_subweapon.c) supplies the player snapshot, the camera viewport, the
 * FSM (hearts + training-dummy target), and two collision hooks.  Render and
 * trace read the public state below directly.
 *
 * Units: pixel coordinates are integers (engine `pixel()` = floor of Q16),
 * UVs/angles are engine raw units (12-bit angles), hp/hearts are engine
 * units.  Engine.js references: 1301-1310 (RNG), 1311-1324 (trig/atan),
 * 1411-1456 (quads/strip/crash bolt), 1457-1557 (bolt updates/lightnings),
 * 1559-1622 (shot), 1624-1695 (crash circle), 5595-5612 (updateAgunea),
 * 5613-5724 (trySubweapon/tryCrash; FSM owns the player part).
 */
#ifndef RICH_AGUNEA_GAME_H
#define RICH_AGUNEA_GAME_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_AG_MAX_SHOTS       4
#define RICH_AG_MAX_CIRCLES     2
#define RICH_AG_MAX_LIGHTNINGS  24
#define RICH_AG_MAX_QUADS       40

/* Blueprint / entity constants (engine.js:1327-1329). */
#define RICH_AG_BP_SHOT         51
#define RICH_AG_BP_HIT          52
#define RICH_AG_BP_CIRCLE       67
#define RICH_AG_BP_BOLT         68
#define RICH_AG_ENTITY_SHOT     0x2C
#define RICH_AG_NFI_SHOT        10
#define RICH_AG_NFI_CIRCLE      32
#define RICH_AG_CIRCLE_BOX      0x80

/* Engine CLUT identifiers mapped to agunea_pal[] rows 0/1/2. */
#define RICH_AG_CLUT_BLUE       0u
#define RICH_AG_CLUT_WHITE      1u
#define RICH_AG_CLUT_FLASH      2u

/* SFXREF ids (engine.js:206-217); passed to RichSfxPlay by the caller. */
#define RICH_AG_SFX_WEAPON_SWISH_C 0x60Cu
#define RICH_AG_SFX_THUNDER_B      0x665u
#define RICH_AG_SFX_VO_ATTACK_A    0x6F9u
#define RICH_AG_SFX_VO_ATTACK_B    0x6FAu
#define RICH_AG_SFX_VO_ATTACK_C    0x6FBu
#define RICH_AG_SFX_VO_YELL        0x6FCu

/* Engine primitive shape record (DRAW_HIDE is bit 0x08 in drawMode). */
typedef struct RichAgQuad {
  int16_t  xy[8];      /* 4 corners: x0,y0,x1,y1,x2,y2,x3,y3 (s16) */
  uint16_t u[4];       /* engine UVs, page-relative */
  uint16_t v[4];
  uint8_t  clut;       /* RICH_AG_CLUT_* */
  uint8_t  rgb[3];     /* 0..255 brightness components */
  uint16_t priority;   /* engine OT priority (0xC1/0xC2) */
  uint16_t drawMode;   /* engine drawMode bits (0x08 hidden) */
  uint8_t  hidden;     /* cached (drawMode & 0x08) != 0 */
  uint8_t  pad;
} RichAgQuad;

/* Contact target handed back by projectileHit.
 * kind 0 = none, 1 = live FSM training dummy, 2 = external snapshot
 * (container pseudo-target), 3 = persistent SMW sprite handle (entityId =
 * sprite slot + 1; re-resolved each tick through host.resolve_target). */
#define RICH_AG_TARGET_SMW 3u
typedef struct RichAgTarget {
  uint8_t kind;
  int32_t entityId;
  int32_t x, y;        /* pixel coordinates used by agStep 3/4 attach */
  int32_t hp;
  uint8_t hitboxState;
  uint8_t pad[3];
} RichAgTarget;

/* Caller-supplied collision/SFX hooks.  All may be NULL in pure tests. */
typedef struct RichAgHost {
  void *user;
  void (*sfx)(void *user, uint16_t sfx_id);
  /* Break every breakable overlapping the box (engine breakContainersInBox,
   * engine.js:1396-1410), REGARDLESS of invuln.  Fills *first (kind=2,
   * entityId=0, hp=0) for the first broken thing and returns count. */
  int (*hit_containers)(void *user,
                        int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                        uint8_t hitboxState, RichAgTarget *first);
  /* Test live SMW sprites overlapping the box (after the dummy misses).
   * Returns 1 and fills *out (kind=2 snapshot) on hit, else 0. */
  int (*hit_sprites)(void *user,
                     int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                     uint8_t hitboxState, RichAgTarget *out);
  /* Re-resolve a persistent kind-3 external target (SMW sprite slot) each
   * attach tick: update x/y/hp/hitboxState and return 1 while alive, or
   * return 0 if removed/dead (caller keeps the last snapshot with hp=0 so
   * engine's stickTick==0 first attach tick still runs, then releases). */
  int (*resolve_target)(void *user, RichAgTarget *t);
} RichAgHost;

/* Per-tick input snapshot, taken after rich_fsm_step for this tick. */
typedef struct RichAgTickCtx {
  RichFsm *fsm;            /* hearts + training dummy (required) */
  uint32_t tick;           /* engine world.tick (= fsm->tick) */
  int32_t  playerX_q16;
  int32_t  playerY_q16;
  int32_t  playerHurtCy_q16; /* hurtboxOf(p).cy in Q16 */
  int8_t   facing;
  uint8_t  aguneaHeld;
  int32_t  viewX, viewY;   /* aguneaScreen (SMW camera mirror) */
  RichAgHost host;
} RichAgTickCtx;

typedef struct RichAgShot {
  uint8_t  active;
  uint8_t  dead;
  uint8_t  agStep;       /* 0..4 */
  int8_t   dir;          /* -1/+1, set at setup */
  uint8_t  freeHitUsed;
  uint8_t  invuln;
  uint8_t  line[3];
  uint8_t  lineHidden;
  uint8_t  linePriority;
  uint8_t  zPriority;
  uint8_t  hitEnemy;
  uint8_t  hitFlags;
  uint8_t  contact;      /* contact acquired this tick */
  uint16_t serial;       /* unique per spawned shot (hit-bolt parent link) */
  int32_t  x, y, ox, oy, vx; /* pixel ints */
  int32_t  box_cx, box_cy;
  int16_t  halfW, halfH;
  uint32_t readyTick;
  int32_t  stickTick;    /* engine s16 */
  uint16_t lineDrawMode;
  int32_t  entityId;     /* 0 or RICH_AG_ENTITY_SHOT */
  RichAgTarget parent;   /* bound target for agStep 3/4 */
} RichAgShot;

typedef struct RichAgCircle {
  uint8_t  active;
  uint8_t  dead;
  uint8_t  crashStep;    /* 0..6 */
  uint8_t  crashT;
  uint8_t  invuln;
  uint8_t  hitEnemy;
  uint8_t  hitFlags;
  uint8_t  contact;      /* contact acquired this tick */
  uint8_t  flashInit;    /* quad[0] flash swap applied */
  int32_t  x, y;         /* pixel ints */
  int32_t  playerX, playerY; /* pixel at ready tick, tracked by dx/dy */
  int32_t  box_cx, box_cy;
  int16_t  halfW, halfH; /* 0 or 0x80 */
  int32_t  flashHalf, flashFade;
  uint32_t readyTick;
  uint8_t  thunderShuffled[8];
  uint8_t  thunderShuffledValid;
  RichAgQuad quads[4];
} RichAgCircle;

typedef struct RichAgLightning {
  uint8_t  kind;         /* 0 = hit (BP52), 1 = crash (BP68) */
  uint8_t  pending;
  uint8_t  dead;
  uint8_t  octant;       /* pending crash octant 0..7 */
  uint32_t factoryTick;  /* queued tick: skip update this tick */
  int32_t  px, py;       /* pending: crash x,y or hit jitter x,y */
  /* Hit-bolt parent (index + serial of the shot at queue time). */
  uint8_t  parentSlot;
  uint16_t parentSerial;
  uint8_t  hasParent;
  /* Materialization snapshot for crash-bolt render delta. */
  int32_t  playerX, playerY;
  /* Hit-bolt state. */
  uint8_t  step;         /* hit 1..3; crash-bolt 1..6 */
  uint8_t  substep;
  uint8_t  index;
  uint8_t  repeat;
  int16_t  angle;
  int16_t  turn;
  /* Crash-bolt state (count shared with hit reveal fade counter). */
  uint8_t  count;
  uint16_t seed;
  uint8_t  crashOctant;
  uint8_t  nquads;       /* hit: 40, crash-bolt: 15, pending: 0 */
  RichAgQuad quads[RICH_AG_MAX_QUADS];
} RichAgLightning;

typedef struct RichAgState {
  uint32_t rng;          /* BIOS LCG state; init/reset = 1 */
  uint16_t nextSerial;
  uint8_t  lastGrunt;    /* 0..5 from the latest agunea attempt, 0xFF none */
  /* One-tick events consumed by rich_subweapon.c after rich_ag_tick(). */
  uint8_t  ev_shot_despawned;
  uint8_t  ev_crash_latch;
  uint8_t  ev_crash_despawned;
  /* Last processed tick snapshot (renderer/trace). */
  int32_t  tick;
  int32_t  viewX, viewY;
  int32_t  playerPx, playerPy;
  uint8_t  lightningCount;
  uint8_t  pad[3];
  RichAgShot shots[RICH_AG_MAX_SHOTS];
  RichAgCircle circles[RICH_AG_MAX_CIRCLES];
  RichAgLightning lightnings[RICH_AG_MAX_LIGHTNINGS];
} RichAgState;

/* Zero all state, RNG state = 1, lastGrunt = 0xFF. */
void rich_ag_init(RichAgState *st);

/* LCG next() (engine.js:1301-1310): state = state*0x41C64E6D + 0x3039;
 * returns (state >> 16) & 0x7FFF. */
uint16_t rich_ag_rng_next(RichAgState *st);

/* Called by the FSM's trySubweapon for every valid id attempt (even when the
 * chain/heart guards later reject).  For plw == 9 consumes one RNG draw into
 * lastGrunt (grunt is 0..5); other ids leave lastGrunt = 0xFF. */
void rich_ag_on_subweapon_attempt(RichAgState *st, uint8_t plw);

/* Trig/atan helpers using rich_agunea_math_tables.h. */
int32_t rich_ag_rcos(int32_t a);
int32_t rich_ag_rsin(int32_t a);
int32_t rich_ag_ratan2(int32_t y, int32_t x);

/* Advance one tick exactly like engine stepPlayer's Agunea portions:
 *   1. updateProjectiles' invuln-- for EXISTING shots/circles
 *   2. spawn shot (+3 ready) and/or crash circle (+19 ready) from this
 *      tick's trySubweapon/tryCrash success events (no invuln-- this tick)
 *   3. updateAgunea: per-shot/circle contact gate + projectileHit +
 *      updateAguneaShot/updateAguneaCircle
 *   4. updateLightnings (reverse array order, skip factoryTick == tick,
 *      materialize pending, update, splice dead)
 * Fills ev_* events for this tick and the view/player/tick snapshot. */
void rich_ag_tick(RichAgState *st, const RichAgTickCtx *ctx,
                  uint8_t spawn_shot, uint8_t spawn_crash);

/* Count of live shots + circles + lightnings (diagnostics). */
int rich_ag_live_count(const RichAgState *st);

#endif /* RICH_AGUNEA_GAME_H */
