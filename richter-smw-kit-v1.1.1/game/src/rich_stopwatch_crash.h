/* rich_stopwatch_crash.h - Stopwatch crash (crash id 27, PLW 6 crash),
 * crash-only module: E57 controller (BP65), 4x E55 watches (BP63),
 * 2x E58 iris timers per watch (BP66) and BP4 ember children.
 * The NORMAL stopwatch (PLW 6, E55 idx0 + E56 circle BP64) is a
 * different module and is NOT implemented here; this file only
 * reserves the shared draw/upload ownership ahead of it (see the
 * integration contract below).
 *
 * Spec sources (static research, no runtime test by this agent; the
 * user is the sole tester):
 *   port/gen/exact_tasks/subweapon_import/reports/
 *     research_w7_stopwatch.md (813-line corrected version, SS1-9)
 *     verify_w7_stopwatch.md   (final PASS-WITH-CORRECTIONS, applied:
 *       births T+1/+18/+35/+52, controller dead T+52, latch *event*
 *       T+27 -> FSM exit T+28, freeze clear T+584, 4 watches with
 *       chain anchor +-16/-16 per prev watch, E58 iris 25 updates,
 *       session19 S15 deletions: crash watches use strip+embers
 *       instead of native sparkle E64/lightning E65 -- both budgeted
 *       ABSENT -- and E58 draws nothing (native framebuffer copy))
 *     agunea_lessons_learned.md, subweapon_source_inventory_and_
 *       blueprint.md SS3, research/06_stopwatch.md SS8.6.
 *   Executable spec: out/session19/runtime/engine.js
 *     (spawn 4236-4250, controller spawn 4274-4280, timers 4325-4327,
 *      visuals 4650-4739, post 4770-4834, updateStopwatch 4835-4895,
 *      controller/timer 5038-5063, draw 7039-7096, factory pipeline
 *      4030-4089, tick order 2740-2764).
 *   Native tiebreaker: DEC/src/ric/319C4.c (E58 645-765, controller
 *   1140-1176, circle 1508-1579, body 1588-1993), DEC/include/sfx.h.
 *
 * ------------------------------------------------------------------
 * REQUIRED INTERFACE (guarded #ifdef RICHTER_PORT)
 * ------------------------------------------------------------------
 *   RichStopwatchC_Reset()        level-load reset (pools, RNG seed 1,
 *                                 bake keys, freeze; see lifecycle)
 *   RichStopwatchC_Tick()         one gameplay tick, AFTER
 *                                 rich_fsm_step (normal RichSub_Tick
 *                                 position); activation is the
 *                                 one-tick out->spawn_crash == 27.
 *   RichStopwatchC_Draw()         OAM emit (low pool 0..63) + palette
 *                                 claim (lazy, only while emitting)
 *   RichStopwatchC_Upload()       VRAM upload; mode-20 only (caller's
 *                                 gate), only while this frame's Draw
 *                                 mapped cells and Agunea drew 0
 *   RichStopwatchC_Count()        live controller+watches+timers
 *                                 (upload gating / arbitration key;
 *                                 NOT the projectile_live[6] delta --
 *                                 see item 7)
 *   RichStopwatchC_OnAttempt()    pre-guard attempt hook: deliberate
 *                                 no-op (lazy-init only, see below)
 *   RichStopwatchC_FreezeActive() 1 while the time-freeze should hold
 *
 * ------------------------------------------------------------------
 * TICK CONTRACT (session19-exact absolutes; T = the Tick call whose
 * out->spawn_crash == 27; verify N2 newborn guard is explicit)
 * ------------------------------------------------------------------
 *   T         yell 0x6FC; E57 controller born step 2 (step-0->1
 *             fallthrough already queued watch 1, due T+1); no
 *             controller/watch/timer update on T.
 *   T+1       watch 1 BORN (factory post-tail: lerp init + growth +
 *             visuals) and freeze SET (crashIndex 1 < 2); E58 timers
 *             scheduled A due T+2 / B due T+4 (factory at W, entity
 *             skip on W). Watch 1 first UPDATE T+2.
 *   T+16     controller step-2 timer passes 15 -> step 3.
 *   T+17/+18  watch 2 queued / BORN; timers due +1/+3 of its birth.
 *   T+27     E58 timer-A of watch 1 reaches step 3 (25 updates:
 *             born T+2, updates T+3..T+27): rich_fsm_crash_latch()
 *             is called THIS tick (the latch *event* L = T+27).
 *   T+28     FSM exit (latch_at_tick_start snapshot taken at the
 *             T+28 rich_fsm_step). The module never touches the FSM
 *             exit state itself.
 *   T+35/+52  watches 3 / 4 BORN (queued T+34 / T+51).
 *   T+52     controller step 8: dead (same tick watch 4 is born in
 *             the factories phase after the updates).
 *   T+584    watch 4 step 7 (532 updates from birth+1: B4=T+52):
 *             freeze CLEARED, slot freed, watch dead. Its BP4 ember
 *             materialises this same tick in the factories phase.
 *   Per watch: 532 updates = steps 1(18)+2(11)+3(486)+4(1)+5(4)+
 *   6(11)+7(1). NEVER hardcode 496/487 (research do-not-retune).
 *   E58 per watch: born W+1 / W+3, 25 updates, step-3 latch tick
 *   W+26 (only watch-1 timer-A is load-bearing; the other 7 timers
 *   latch silently in session19 -- this module guards with a
 *   per-cast latch flag so a stale unk4e=1 can never linger).
 *
 *   Internal Tick phase order (session19 pipeline adapted to a
 *   post-FSM-step call; absolutes above are unaffected):
 *     A. updates of entities existing at tick start, REVERSE
 *        creation serial (session19 reverse projectiles loop):
 *        controller, watches (newest first -- load-bearing for the
 *        prev-watch anchor read and for RNG draw order), E58
 *        timers, embers. Newborns (born == this tick) are skipped.
 *     B. crash attempt: out->spawn_crash == 27 -> yell + controller
 *        creation (step 2) + watch-1 factory due next tick.
 *     C. factories due this tick, reverse creation order: watch
 *        births (post-tail only), timer activations (no update on
 *        the activation tick), ember materialisations (1 RNG draw
 *        each, AFTER this tick's watch updates -- session19
 *        factory-pass timing; the ember's own vy is placeholder
 *        decoration, its draw position in the stream is the
 *        session19 one).
 *
 *   Watch machine (updateStopwatch + stopwatchPost, transcribed):
 *     switch -> post -> (no hitbox sync matters: halves stay 0x0
 *     and hitboxState 0). Step-7 entry on the step-7 *update*
 *     returns before post; the step-6->7 transition tick still
 *     runs post with step==7 (no lerp/growth/RNG, visuals only).
 *     Anchor (post, step<5): idx<2: tx = player.x + (player facing
 *     left ? +8 : -8), ty = player.y - 16. idx>=2: prev watch =
 *     same-cast watch idx-1 from the slot table, tx = prev.x +
 *     (PLAYER facing left ? +16 : -16), ty = prev.y - 16; empty
 *     slot => own position. Lerp: fixX += trunc((txF-fixX)/12),
 *     fixY += trunc((tyF-fixY)/4) (C trunc division, Q16 fixX is
 *     authoritative). Facing hysteresis (inside step<5, after the
 *     lerp): wantLeft = player facing (idx<2) / prev watch facing
 *     (idx>=2, player facing if no prev); adopt only when crossed
 *     or within FIX(1) of the anchor.
 *     Growth (post, step<3): sw82 += 4 while <100 (reaches 100 at
 *     the 25th increment incl. spawn), sw80 += 0x80 while <0x1000
 *     (29 increments incl. spawn, stops 0xE80).
 *     RNG accumulator (post, 3<=step<5, ONLY if sw84 <= 0x100000):
 *     draw1 -> sw88 (sw90 latch: (r%0x40+0x200)*0x100 and clears
 *     sw90, else (r%0x80+0x100)*0x100); draw2 -> sw80 sign flip
 *     +-(r%0x40+0x40) by current sign. Then always (in 3<=step<5):
 *     sw84 += sw88; sw88 -= 0x4000. Exactly 2 draws per qualifying
 *     tick, 0 above threshold; sw90 is set at each 81-tick digit
 *     decrement and consumed by the next qualifying draw1.
 *     Steps: 1: sw84+=0x18000, >=0x1A0000 -> 2. 2: sw84-=0x10000,
 *     <=0x100000 -> swT=5, SFX 0x6A1, ->3 (post sees step 3: RNG
 *     runs this tick). 3: sw7E++; >0x50 -> SFX 0x6A1, sw7E=0,
 *     sw90=1, swT--; swT<0 -> 4 (post sees step 4). UV arm when
 *     swT<5 && step==3: sw92 = swT>=10 (never fires: swT starts 5
 *     and only decrements; tens branch therefore unreachable and
 *     units-only drawing is exact). 4 (1 tick): hop fixX +=
 *     (own facing left?+6:-6)<<16, fixY -= (sw84>>16)<<16 using
 *     the LIVE pre-post sw84 (never a hardcoded -17); swT=0; ->5
 *     (session19 S15: crash watches take the NORMAL strip path,
 *     step 4->5 always -- no native step4->7 shortcut, no E64).
 *     5: swT++; >=4 -> SFX 0x6A4, ->6. 6: swT++; >14 -> queue BP4
 *     ember (due next tick), ->7. 7: freeze clear iff
 *     crashIndex == cast last-born index; slot clear; dead.
 *   Digit/strip visuals are recomputed in every post (spawn tick
 *   included): body centre = floor(pos) + (facingLeft?+6:-6),
 *   floor(posY) - (sw84>>16); digits anchored py = floor(posY)-14,
 *   visible iff step==3 && swT<5 (first 81 step-3 ticks hidden at
 *   swT=5, then 4,3,2,1,0 x 81 ticks); strip step>=5:
 *   fw=max(1,8-swT), fh=min(0x80,(swT<<5)+12), flash = (step6 ||
 *   (step5 && swT>=4)), recorded CLUT 0x15F only step5&&swT>=4
 *   else 0x17F (every DRAWN flash frame records 0x17F, verify C5;
 *   the port draws by rgb phase, the CLUT record is kept in the
 *   watch record for trace parity).
 *   No damage of any kind: hitboxState 0, halves 0x0, no
 *   DamageRect/HitBlock calls (session19 forces [0,0]/state0 at
 *   every spawn; E65's native 8x8/state2 box is never spawned).
 *
 *   Freeze window (research SS2.6/SS4.5): s_freezeCount is
 *   incremented at watch-1 birth (T+1) and decremented at the
 *   last-born watch's step 7 (T+584 in an undisturbed cast).
 *   RichStopwatchC_FreezeActive() therefore reads 1 from T+1
 *   through T+583 *as sampled after that tick's RichStopwatchC_Tick*
 *   (the PM-site sampling point), and 0 at T+584 (the clear runs
 *   in Phase A of the T+584 Tick, before the same frame's PM).
 *   The latch at T+27 does NOT start the freeze (it starts at
 *   watch-1 birth); the FSM crash-lock exit at T+28 does NOT end
 *   it. Sentinel semantics in session19 (999999) make the window
 *   effectively binary; this module keeps an explicit count.
 *   fsm->freeze_timer sync: while active this module writes
 *   fsm->freeze_timer = 255 at the END of Tick (post-decrement
 *   position: rich_fsm_step already decremented this tick), and
 *   writes 0 only on the tick its own count falls to 0. If a
 *   NORMAL stopwatch module is also wired, integration must
 *   recompute fsm->freeze_timer from the OR of both modules'
 *   FreezeActive() after both Ticks (255 while either holds, 0
 *   when neither does) -- that recomputation overrides these
 *   writes and keeps the tryCrash gate (eq==6 && freeze_timer>0,
 *   before the heart charge) correct for both. First legal
 *   recast is then the tick AFTER the clear tick (research D9
 *   1-tick delta vs session19, documented there).
 *
 * ------------------------------------------------------------------
 * RNG OWNERSHIP
 * ------------------------------------------------------------------
 * Self-contained copy of the session19 BIOS LCG (seed 1 at Reset:
 * state = state*0x41C64E6D + 0x3039, out = (state>>16)&0x7FFF),
 * same copy as rich_rebound_crash.c. Session19 shares one stream
 * (world.aguneaRng) whose identity vs PSX rand() is unresolved in
 * the oracle itself (engine.js:4816-4819); the draw DISCIPLINE
 * (2/qualifying tick in fixed order + 1 deferred ember draw per
 * watch despawn, in factories phase) is exact, the stream
 * interleaving against Agunea/normal-weapon draws is the
 * documented per-module-stream divergence (Agunea precedent).
 * Nothing else in this module draws. OnAttempt draws nothing.
 *
 * ------------------------------------------------------------------
 * FREEZE HOOK -- REQUIRED INTEGRATION DESIGN (research SS4.5,
 * verify C3/N1-N3; this module edits NO shared files)
 * ------------------------------------------------------------------
 * RichStopwatchC_FreezeActive() is a pure query (1/0, no side
 * effects beyond lazy init). Integration must implement the
 * call-site wrapper at ONLY the in-level per-frame
 * ProcessNormalSprites() site smw_00.c:2457, guarded exactly like
 * the neighbouring port hooks (verify N3), e.g.:
 *
 *   #ifdef RICHTER_PORT
 *       uint8_t saved = flag_sprites_locked;
 *       if (RichStopwatchC_FreezeActive() || RichNormalFreezeActive())
 *           flag_sprites_locked = (uint8_t)(saved | 1u);
 *       ProcessNormalSprites();
 *       if ((RichStopwatchC_FreezeActive() || RichNormalFreezeActive()) &&
 *           flag_sprites_locked == (uint8_t)(saved | 1u))
 *           flag_sprites_locked = saved;   (restore iff untouched)
 *   #else
 *       ProcessNormalSprites();
 *   #endif
 *
 * Semantics (mandatory): the restore comparison is against the
 * INJECTED value (saved|1); any PM-internal write (counting locks
 * 47/32/countdowns, clears, =1 sets) is preserved verbatim. If
 * saved was already odd, (saved|1)==saved and the restore is a
 * no-op write of the same value. The other three PM sites stay
 * UNINJECTED: smw_00.c:1579 and :1636 (mode-12 prepare) and
 * smw_02.c:2961 (LoadSublevel). Mode-7 bosses are outside PM
 * (smw_00.c:1583-1597) and stay UNFROZEN (verify C3 #11; research
 * Q4 default "accept" -- enumerate, do not "fix" here).
 * Before enabling, integration must run the research SS7.2 spike:
 * audit exact-value readers of flag_sprites_locked inside the PM
 * tree (84 hits in smw_01.c + cluster handlers) for truthiness-only
 * reads, and confirm RichSub_Reset clears the freeze before
 * in-level play resumes (this module's Reset zeroes its count;
 * ordering vs the prepare-time PM passes is moot by the
 * 2457-only gating, but must be confirmed on the live build).
 *
 * Enumerated interactions integration inherits with the wrapper
 * (research SS4.5 #1-12; all verified statically there):
 *   1. PM-entry resets always run (carry copy, on-solid clear,
 *      Yoshi slot reset) before the lock checks.
 *   2. ALL 7 sprite decrement tables freeze during the injected
 *      pass (1540/154c/1558/1564/1fe2/15ac/163e).
 *   3. Handlers still dispatch under lock: init runs, status-8
 *      handlers draw (camera already scrolled before PM) but gate
 *      movement/anim on !flag_sprites_locked; death anims pause.
 *      Frozen enemies stay hittable: the rich whip/Agunea passes
 *      run pre-injection and are unaffected.
 *   4. Cluster sprites freeze too.
 *   5. Pickups still COLLECT under lock (contact has no lock
 *      guard): mushroom/fire writes are preserved by the
 *      restore-iff-untouched semantics; this is also the
 *      item-box weapon-swap path while frozen.
 *   6. Vanilla grow/fire/keyhole/goal locks close the rich gate
 *      (rich_step_tick), so RichStopwatchC_Tick stops being
 *      called: watches, controller, timers AND the freeze window
 *      stretch in wall-clock (grow ~47t, fire 32t, keyhole 48t).
 *      The T+584 clear is in gameplay ticks, not wall ticks.
 *      Pause/message likewise: nothing ticks, persist-and-resume
 *      (research D8 divergence from native pauseEnemies).
 *   7. Standing on a solid sprite is handler-dependent (lock
 *      guards vary by family; springboard writes player_ypos):
 *      platform/Yoshi/springboard outcomes must be tested per
 *      family live (research S17) -- blanket drop-through is
 *      unproven. Yoshi riding is recomputed under lock; Richter
 *      may walk off a frozen Yoshi.
 *   8. Counting locks (47/32/countdowns) are truthiness-read by
 *      almost all handlers; saved|1 over an even countdown is
 *      corrected by the restore except exact-value readers for
 *      one pass -- the spike above exists for exactly this.
 *   9. Whip scoring during freeze is immediate; a killed
 *      sprite's death anim resumes on release.
 *  10. Block bumps/?-blocks via the whip are unaffected (rich
 *      side runs before injection).
 *  11. Camera scrolls before PM, so frozen sprites redraw at the
 *      correct screen position with stale logic state.
 *  12. Goal/end-level during freeze closes the gate; the next
 *      level load resets (item 5 below). No stuck freeze may
 *      survive a pipe/death/level load: Reset clears it.
 *
 * ------------------------------------------------------------------
 * RENDER (crash watches only; E58/E64/E65 draw nothing)
 * ------------------------------------------------------------------
 *   - Body: GT4 quad-at-centre rotating/scaling -> lazy bake.
 *     Source decoded once from stopwatch_frames[0] groups
 *     (stopwatch_f0_g) to a 16x24 index image (pivot 8,12). Per
 *     watch-slot cache key (bucket=(sw80&0xFFF)>>7 i.e. 32 buckets
 *     of 11.25 degrees, halfW, halfH, facingLeft): dest 32x32,
 *     inverse-rotate by bucket angle with RICH_AG_RCOS/RSIN
 *     (rich_agunea_math_tables.h, the session19 tables), NN sample
 *     u = rx*16/(2hw)+8, v = ry*24/(2hh)+12 in doubled-coord
 *     floor form (ag_src_index pattern), source x pre-mirrored iff
 *     facing RIGHT (canvas R*S), no OAM flip. Skip the body when
 *     hw==0 || hh==0 (native DRAW_HIDE at 0x0; research D4).
 *     4 entries/watch at (drawX-16-camX, drawY-16).
 *   - Digits: sheet assembled via stopwatch_frames[1] groups
 *     (stopwatch_f1_g[8] -- the exported RichSubFrame's groups
 *     pointer IS that static table) to a 104x16 index sheet,
 *     glyph crop (sheetX,0,6,9) verbatim (digit 0 opaque y=2..8,
 *     digits 1-9 y=1..8, both inside the 9-row crop; verify C7).
 *     Per-slot cache key (digit,boxW,boxH): NN scale 6x9 -> box,
 *     centred in 32x32, drawn centred (ax,py). Skip when hidden
 *     or boxW<4 (drops the e=2,3,78 slivers; e=79 has w=0 and is
 *     already skipped). 4 entries/watch.
 *   - Strip: solid 16x16 stamps, 1 column x ceil(2fh/16) rows
 *     (<=16) at the ENTITY centre (not the body centre), session19
 *     solid colours: pale rgba(200,210,255) pre-flash, (0x40,0x40,
 *     0x60) flash. Alpha 0.55/0.85 has no SNES equivalent -- the
 *     solid stamp is the locked family approximation (D7).
 *   - Embers (BP4): logic+RNG only, drawn as nothing (session19
 *     eid5 is a zero-pixel 1x1 tile; budgeted absent visually,
 *     kept for stream discipline -- Rebound precedent).
 *   - Ring (E56 circle): NORMAL stopwatch only; never spawned by
 *     a crash cast. Its 1 VRAM cell stays reserved in the plan
 *     below for the normal module; this module spends 33 cells.
 *   - E58 iris: 25 updates of logic, zero pixels (D2: native is a
 *     framebuffer copy; session19 records wedges and draws
 *     nothing). E64 sparkle / E65 lightning: deleted in session19
 *     S15, budgeted absent (D1); no tiles uploaded for them.
 *
 *   VRAM (research SS5.5, brief): homes >= RICH_SUB_HOME_FIRST
 *   (slots >= 0x52), 2-row cells keep member slots +1/+16/+17
 *   in-bank <= 0x1FF by construction. Per frame this module
 *   STREAMS at most 33 2x2 cells from the Agunea cell universe in
 *   its allocation order (bank-0 rows 6..14 even cols skipping the
 *   0xE0 line cell, then bank-1 cells): body 16 (4 watches x 4
 *   quadrants) + digits 16 + strip 1 = 33, + ring 1 reserved for
 *   the normal module = the 34-cell plan, <= Agunea's footprint.
 *   Bank-1 cells 61..63 (slots 0x1EA..0x1FF) are the HUD icon span
 *   and are NEVER produced. Upload writes only this frame's
 *   mapped cells, only while active (streamValid), and rewrites
 *   them every active frame -- there is no persistent bake in
 *   VRAM, so an ownership switch can never show stale tiles (the
 *   SS4.7 Invalidate requirement is satisfied structurally).
 *   Upload runs from the single mode-20 RichSub_Upload site
 *   before RichVramPager_Frame; never outside mode 20.
 *
 *   Palette (research SS5.6): logical id 4 = stopwatch_pal[0]
 *   (0x17F body), prio 13; id 5 = stopwatch_pal[1] (0x186 digits),
 *   prio 14; id 6 = custom solid row built per frame from the
 *   strip phase present, prio 15. Registration is LAZY on the
 *   first successful emit of each id this frame, and NO id is
 *   registered (nothing emitted) while Agunea entries > 0 (see
 *   arbitration). Unassigned id => pager hides those entries
 *   (graceful; base rows are never stolen).
 *
 *   OAM: low pool 0..63 only (RichOam_AllocLow). Drop order is
 *   deterministic: bodies (birth order 1..4, whole-watch atomic)
 *   -> strip stamps (birth order, per-stamp) -> digits (birth
 *   order, whole-watch atomic). Ring (normal module) drops first
 *   of all when wired. Worst crash frame 16+16+16 = 48 <= 64
 *   before SMW claims; quadrant cull is silent (sx [-16,255],
 *   sy [0,224) -- sy<0 quadrants culled whole), budget failures
 *   count as dropped.
 *
 *   Agunea arbitration (brief: gate on LastEntries()==0 AND
 *   document the suppression requirement -- both are used):
 *   Draw/Upload self-gate on RichAgDraw_LastEntries()==0 (Axe
 *   precedent: while Agunea drew entries this frame the borrowed
 *   homes and palette ids 4/5/6 are Agunea's -- emit nothing,
 *   register nothing, never upload). Integration ADDITIONALLY
 *   suppresses Agunea while stopwatch owns (Rebound precedent,
 *   research SS4.7 latest-spawn policy): RichSub_Draw clears
 *   RichAgDraw_SetSuppressed(0) each frame, then if
 *   RichStopwatchC_Count()>0 and stopwatch is the draw owner,
 *   calls RichAgDraw_SetSuppressed(1) BEFORE RichAgDraw_Frame
 *   (LastEntries then reads 0 and this module may draw). The
 *   same exclusivity applies against the other Ag-footprint
 *   borrowers (Axe/Vibhuti crash): integration must call
 *   exactly one borrower's Draw/Upload per frame (latest-spawn
 *   owns; suppressed logic keeps ticking; on owner despawn the
 *   borrower re-uploads from its own streaming map). Gating only
 *   the upload is NOT sufficient (borrower OAM would point into
 *   overwritten homes).
 *
 * ------------------------------------------------------------------
 * INTEGRATION CONTRACT (later wiring step, all mandatory; this
 * module edits no shared files)
 * ------------------------------------------------------------------
 *   1. RichSub_Tick: call RichStopwatchC_Tick(fsm, out,
 *      (uint32_t)fsm->tick) every gameplay tick after
 *      rich_fsm_step (the Boxes4 block position). Detection is
 *      internal (out->spawn_crash == 27). The module plays the
 *      0x6FC yell itself on T; do NOT also play it in the
 *      dispatcher for id 27. All other SFX below are likewise
 *      played by the module.
 *   2. Zero BOTH legacy entries kCrashTicks[27] and
 *      kCrashLatch[27] (staging values 583/1) AND exclude id 27
 *      from the legacy crash controller and the generic
 *      pending/bolt path (verify C9: remove the 583-tick latch
 *      path entirely -- no exclude-branch-only fix; the module
 *      latch at T+27 is the only latch). Never also
 *      ent_spawn_bolt for PLW 6 crash watches.
 *   3. Freeze: implement the smw_00.c:2457 wrapper above; OR
 *      RichStopwatchC_FreezeActive() with the normal stopwatch
 *      module's freeze (if any) in the wrapper predicate; sync
 *      fsm->freeze_timer from the OR after both Ticks (see the
 *      freeze-window note). Do NOT inject the other PM sites.
 *   4. Draw: RichAgDraw_Frame FIRST (with suppression per the
 *      arbitration paragraph), then RichStopwatchC_Draw().
 *   5. Upload: from RichSub_Upload (mode-20 site only, before the
 *      pager): upload Agunea ONLY if RichAgDraw_LastEntries()>0
 *      (existing gate), then RichStopwatchC_Upload() -- its
 *      internal LastEntries==0 + streamValid checks make a gated
 *      frame a no-op, but an UNCONDITIONAL Agunea upload on a
 *      zero-entry frame would clobber the borrowed homes, so the
 *      Agunea gate in item 4's suppression flow is mandatory.
 *   6. Reset: RichSub_Reset -> RichStopwatchC_Reset() (also
 *      clears s_freezeCount and all bake keys). Pause/message/
 *      grow/keyhole: persist (Tick simply stops being called).
 *      LiveCount: += RichStopwatchC_Count().
 *   7. projectile_live[6]: the module maintains it internally --
 *      +1 (capped 255) at each watch birth, -1 (floored 0) at
 *      each watch step-7 death, using the fsm passed to Tick.
 *      Integration must NOT separately adjust it for crash
 *      watches (the normal module owns its own watch's +1/-1;
 *      Count() above is controllers+watches+timers and must
 *      never be used as the projectile_live delta). Harness
 *      asserts return-to-0 after normal AND crash casts.
 *   8. SFX loader: RichSfxPlay must know 0x6A1, 0x6A4, 0x6AD
 *      (add ids + WAVs sfx/sfx_0x6A1.wav etc.; 0x6FC is already
 *      loaded). Counts per crash cast: yell 0x6FC x1; per watch
 *      alert 0x6AD x1, tick 0x6A1 x7, tink 0x6A4 x1.
 *
 * Canonical references: research_w7_stopwatch.md SS1-9 as corrected
 * by verify_w7_stopwatch.md C1-C14/N1-N5 (N2 newborn guard and N3
 * #ifdef-PORT wrapper applied above; N1 read as Q1/SS9 overlap).
 */
#ifndef RICH_STOPWATCH_CRASH_H
#define RICH_STOPWATCH_CRASH_H

#ifdef RICHTER_PORT

#include <stdint.h>
#include "richter_fsm.h"

/* Identity (research section 1.1). */
#define RICH_SW_PLW                6u    /* PL_W_STOPWATCH (normal) */
#define RICH_SW_CRASH_ID           27u   /* PL_W_27 Stopwatch crash */
#define RICH_SW_BP_WATCH           63u   /* BP63 -> E55 watch */
#define RICH_SW_BP_CIRCLE          64u   /* BP64 -> E56 (normal only) */
#define RICH_SW_BP_CTRL            65u   /* BP65 -> E57 controller */
#define RICH_SW_BP_TIMER           66u   /* BP66 -> E58 iris timer, x2/watch */
#define RICH_SW_BP_EMBERS          4u    /* BP4 -> E5 ember child */
#define RICH_SW_ENT_WATCH          55u
#define RICH_SW_ENT_CTRL           57u
#define RICH_SW_ENT_TIMER          58u

/* SFX ids (RichSfxPlay). 0x6FC already loaded; 0x6A1/0x6A4/0x6AD
 * must be added by integration (loader ids + WAV files). */
#define RICH_SW_SFX_TICK           0x6A1u /* step2->3 + 6x step3 cadence */
#define RICH_SW_SFX_TINK           0x6A4u /* step5->6, once per watch */
#define RICH_SW_SFX_ALERT          0x6ADu /* watch birth, once per watch */
#define RICH_SW_SFX_YELL           0x6FCu /* crash activation tick T */

/* Absolute crash timeline (session19; T = spawn_crash tick). */
#define RICH_SW_BIRTH1             1u    /* watch 1 born T+1 */
#define RICH_SW_BIRTH2             18u   /* watch 2 born T+18 */
#define RICH_SW_BIRTH3             35u   /* watch 3 born T+35 */
#define RICH_SW_BIRTH4             52u   /* watch 4 born T+52 */
#define RICH_SW_CTRL_DEAD          52u   /* controller dead T+52 */
#define RICH_SW_LATCH_EVENT        27u   /* E58 latch event T+27 */
#define RICH_SW_FREEZE_CLEAR       584u  /* freeze clears T+584 */
#define RICH_SW_WATCH_LIFE         532u  /* updates per watch */
#define RICH_SW_WATCHES_PER_CAST   4u

/* Pools. 2 casts of headroom: the FSM crash lock (T+28) plus the
 * freeze gate (T+584) serialise casts in correct integration, so
 * a second cast can only overlap if integration fails to sync
 * freeze_timer; the pools + per-cast records keep even that case
 * defined (anchor/latch/freeze are per-cast). */
#define RICH_SW_MAX_CASTS          2
#define RICH_SW_MAX_CTRL           2
#define RICH_SW_MAX_WATCH          8    /* 2 casts x 4 watches */
#define RICH_SW_MAX_TIMERS         16   /* 2 per watch */
#define RICH_SW_MAX_EMBERS         8
#define RICH_SW_MAX_PEND           24   /* watch/timer/ember factories */

/* Render budgets (research 5.5/5.6). */
#define RICH_SW_STREAM_CELLS       33u  /* body16 + digits16 + strip1 */
#define RICH_SW_CELLS_WITH_RING    34u  /* + ring cell (normal module) */
#define RICH_SW_PAL_BODY           4u   /* stopwatch_pal[0] 0x17F, prio 13 */
#define RICH_SW_PAL_DIGIT          5u   /* stopwatch_pal[1] 0x186, prio 14 */
#define RICH_SW_PAL_SOLID          6u   /* ring/strip solid row, prio 15 */
#define RICH_SW_PRIO               3u   /* SNES OBJ priority bits */

/* Clear all crash state (level load / reset).  Also clears the
 * freeze count and every bake key so a stale upload can never
 * fire and a level transition can never leave enemies frozen. */
void RichStopwatchC_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step
 * with the same (fsm, out) pair plus tick = fsm->tick.  Detects
 * activation via the one-tick out->spawn_crash == 27, plays the
 * 0x6FC yell on that tick, calls rich_fsm_crash_latch(fsm) at
 * T+27 (watch-1 timer-A step 3), maintains
 * fsm->projectile_live[6] (+1 per watch birth / -1 per watch
 * death) and fsm->freeze_timer (255 while frozen, 0 on its own
 * clear tick -- integration recomputes from the OR of both
 * stopwatch modules, see header).  No-op RNG draw on attempts:
 * see RichStopwatchC_OnAttempt. */
void RichStopwatchC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's crash-watch OAM entries (low pool only) and
 * lazily register palette ids 4/5/6.  Call once per mode-20 frame
 * AFTER RichAgDraw_Frame (arbitration reads
 * RichAgDraw_LastEntries()).  Silent (no entries, no palette)
 * while Agunea entries > 0 this frame. */
void RichStopwatchC_Draw(void);

/* Upload this frame's streamed cells to VRAM.  Call from
 * RichSub_Upload (mode-20 gate lives at the smw_rtl.c call site),
 * after the gated Agunea upload and before RichVramPager_Frame.
 * No-op unless this frame's Draw mapped cells, the module was
 * active at Draw time, and Agunea entries are still 0. */
void RichStopwatchC_Upload(void);

/* Live crash entities: controllers + watches + E58 timers
 * (0..26; pendings and embers not counted -- embers are invisible
 * decoration kept for RNG discipline).  Upload gating /
 * arbitration key only; NOT the projectile_live[6] delta. */
int RichStopwatchC_Count(void);

/* Attempt hook, kept for dispatcher symmetry.  Deliberate no-op
 * (lazy-init only): the crash path consumes no pre-guard RNG draw
 * (session19 tryCrash has no grunt draw; the normal-throw grunt
 * belongs to the normal module) and the yell is played here only
 * on the successful spawn_crash==27 event -- integration must NOT
 * also play it for id 27. */
void RichStopwatchC_OnAttempt(void);

/* 1 while the time-freeze should hold (watch-1 birth T+1 through
 * the tick before the T+584 clear, as sampled after that tick's
 * RichStopwatchC_Tick), else 0.  Pure query for the
 * smw_00.c:2457 ProcessNormalSprites wrapper -- see the freeze-hook
 * design in the header top comment. */
int RichStopwatchC_FreezeActive(void);

#endif /* RICHTER_PORT */
#endif /* RICH_STOPWATCH_CRASH_H */
