"use strict";
// Richter real-disc SFX — WebAudio only, lazy AudioContext.
// Primary: extracted VAB/ADPCM WAVs in session4/sfx_samples/ (extract_sfx_vab.py
// from DRA.BIN sfx_config @0x1F554 + SD_RIH.VH/VB; 37800 Hz mono PCM; per-ID
// mains are script-concats for vabid-9). Synth below remains as fallback
// (audit §5A) before samples finish loading or if fetch is unavailable.
// Call timing is exact because the sim is 60 Hz ticks and playSfx is called
// synchronously inline (audit §5).
// Pure: no document/DOM access, no game.js import, no gameplay logic.
// Headless/Node: AudioContext missing -> every play* is a no-op pass-through.

const SFX = Object.freeze({
  WHIP_RATTLE_A: 0x602,
  WEAPON_SWISH_C: 0x60C,
  METAL_CLANG_E: 0x611,
  ELECTRICITY: 0x614,
  GLASS_C: 0x61B,
  GLASS_E: 0x61D,
  RIC_RSTONE_TINK: 0x623,
  ARROW_SHOT_A: 0x625,
  WEAPON_APPEAR: 0x62F,
  CONTAINER_BREAK: 0x632,
  CANDLE_HIT: 0x634,
  WHOOOSH: 0x67E,
  TELEPORT_BANG_A: 0x635,
  TELEPORT_BANG_B: 0x636,
  WALL_DEBRIS_B: 0x644,
  STOMP_HARD_B: 0x647,
  STOMP_SOFT_A: 0x64B,
  FIREBALL_SHOT_B: 0x661,
  THUNDER_B: 0x665,
  NOISE_SWEEP_DOWN_A: 0x672,
  HEART_PICKUP: 0x67A,
  ITEM_PICKUP: 0x67C,
  RIC_HOLY_WATER_ATTACK: 0x68A,
  RIC_CRASH_CROSS: 0x69F,
  CRASH_CROSS: 0x6DF,
  STOPWATCH_TICK: 0x6A1,
  UI_TINK: 0x6A4,
  UI_ALERT: 0x6AD,
  BIBLE_SCRAPE: 0x6B2,
  BIBLE_SWISH: 0x8C3,
  RIC_FLAME_WHIP: 0x6B5,
  VO_ATTACK_A: 0x6F9,
  VO_ATTACK_B: 0x6FA,
  VO_ATTACK_C: 0x6FB,
  VO_YELL: 0x6FC,
  VO_HYDRO_STORM: 0x700,
  VO_PAIN_A: 0x701,
  VO_PAIN_B: 0x702,
  VO_PAIN_C: 0x703,
  VO_PAIN_D: 0x704,
  RIC_WHIP_HIT: 0x705,
  RIC_WHIP_ATTACK: 0x706,
  RIC_SLIDE_SKID: 0x707,
  HYDRO_ATTACK: 0x708,
});

const SFX_START = 0x600, SFX_LAST = 0x8E0;

// Duration/volume table (seconds / 0..1 linear gain). Durations are synth
// envelopes, not sample lengths; timing-exactness is the call cadence
// (audit §3: whip rattle 32f, bible swish 10f, agunea 12f, vibhuti 8f,
// stopwatch 6 ticks). vol 1.0 == PlaySfx fixed vol 0xFFFF (sound.c:1105).
// kind selects the bank-group voicing (audit §5):
//   noise = bandpass-swept buffer source (swish/rattle/clang/glass)
//   blip  = short sine/tri osc (tink/tick/collect/crash-appear)
//   sweep = saw ramp (sweeps/thunder/fireball/teleport)
//   sub   = sine sub-drop (stomps)
//   arp   = vabid-9 multi-note arpeggio (collectibles, holy-water, cross, ticks)
//   grunt = formant-ish saw/tri with lowpass + pitch fall (VO)
const SFX_DEF = Object.freeze({
  [0x602]: { kind: "noise", dur: 0.18, vol: 0.55, f0: 2200, f1: 800, q: 1.2 },
  [0x60C]: { kind: "noise", dur: 0.14, vol: 0.65, f0: 1400, f1: 450, q: 1.0 },
  [0x611]: { kind: "noise", dur: 0.22, vol: 0.70, f0: 3400, f1: 2600, q: 8.0, blipHz: 1800 },
  [0x614]: { kind: "noise", dur: 0.30, vol: 0.60, f0: 4500, f1: 5000, q: 4.0 },
  [0x61B]: { kind: "noise", dur: 0.12, vol: 0.50, f0: 3800, f1: 3200, q: 2.0, blipHz: 2800 },
  [0x61D]: { kind: "noise", dur: 0.18, vol: 0.65, f0: 3400, f1: 2400, q: 2.0, blipHz: 2600 },
  [0x623]: { kind: "blip", dur: 0.07, vol: 0.50, hz: 2200, type: "triangle" },
  [0x625]: { kind: "noise", dur: 0.10, vol: 0.60, f0: 1600, f1: 900, q: 1.5, blipHz: 1400 },
  [0x62F]: { kind: "blip", dur: 0.20, vol: 0.60, hz: 900, type: "triangle", slideTo: 1400 },
  [0x632]: { kind: "noise", dur: 0.28, vol: 0.80, f0: 1200, f1: 300, q: 0.8, blipHz: 500 },
  [0x634]: { kind: "noise", dur: 0.10, vol: 0.50, f0: 900, f1: 600, q: 1.0 },
  [0x67E]: { kind: "noise", dur: 0.35, vol: 0.60, f0: 800, f1: 300, q: 0.7 },
  [0x635]: { kind: "sweep", dur: 0.35, vol: 0.85, f0: 180, f1: 1600 },
  [0x636]: { kind: "sweep", dur: 0.40, vol: 0.90, f0: 220, f1: 1900 },
  [0x644]: { kind: "noise", dur: 0.15, vol: 0.70, f0: 700, f1: 300, q: 0.9 },
  [0x647]: { kind: "sub", dur: 0.25, vol: 0.90, f0: 130, f1: 35 },
  [0x64B]: { kind: "sub", dur: 0.12, vol: 0.50, f0: 110, f1: 45 },
  [0x661]: { kind: "sweep", dur: 0.25, vol: 0.60, f0: 320, f1: 950 },
  [0x665]: { kind: "sweep", dur: 0.60, vol: 0.90, f0: 90, f1: 40, noiseFloor: 0.35 },
  [0x672]: { kind: "noise", dur: 0.30, vol: 0.70, f0: 2400, f1: 400, q: 1.4 },
  [0x67A]: { kind: "arp", dur: 0.35, vol: 0.60, type: "sine", notes: [784, 988, 1174, 1568] },
  [0x67C]: { kind: "arp", dur: 0.30, vol: 0.60, type: "sine", notes: [659, 880, 1108] },
  [0x68A]: { kind: "arp", dur: 0.30, vol: 0.65, type: "triangle", notes: [880, 1100, 1320] },
  [0x69F]: { kind: "arp", dur: 0.45, vol: 0.80, type: "sawtooth", notes: [440, 660, 880, 1100] },
  [0x6DF]: { kind: "arp", dur: 0.50, vol: 0.85, type: "sawtooth", notes: [392, 587, 784, 1046] },
  [0x6A1]: { kind: "arp", dur: 0.05, vol: 0.45, type: "sine", notes: [2000] },
  [0x6A4]: { kind: "arp", dur: 0.06, vol: 0.50, type: "sine", notes: [2600] },
  [0x6AD]: { kind: "arp", dur: 0.15, vol: 0.55, type: "sine", notes: [1200, 1600] },
  [0x6B2]: { kind: "noise", dur: 0.18, vol: 0.55, f0: 1800, f1: 1200, q: 2.5 },
  [0x8C3]: { kind: "noise", dur: 0.16, vol: 0.60, f0: 1000, f1: 500, q: 1.0 },
  [0x6B5]: { kind: "noise", dur: 0.22, vol: 0.70, f0: 700, f1: 250, q: 0.8, sweepHz: 520 },
  [0x6F9]: { kind: "grunt", dur: 0.28, vol: 0.70, f0: 140, formant: 900 },
  [0x6FA]: { kind: "grunt", dur: 0.24, vol: 0.70, f0: 160, formant: 1000 },
  [0x6FB]: { kind: "grunt", dur: 0.22, vol: 0.70, f0: 180, formant: 1100 },
  [0x6FC]: { kind: "grunt", dur: 0.45, vol: 0.85, f0: 170, formant: 1100 },
  [0x700]: { kind: "grunt", dur: 0.60, vol: 0.85, f0: 150, formant: 950 },
  [0x701]: { kind: "grunt", dur: 0.35, vol: 0.80, f0: 200, formant: 1200 },
  [0x702]: { kind: "grunt", dur: 0.30, vol: 0.80, f0: 190, formant: 1150 },
  [0x703]: { kind: "grunt", dur: 0.28, vol: 0.80, f0: 185, formant: 1120 },
  [0x704]: { kind: "grunt", dur: 0.40, vol: 0.85, f0: 175, formant: 1050 },
  [0x705]: { kind: "noise", dur: 0.10, vol: 0.70, f0: 1000, f1: 600, q: 1.2, blipHz: 900 },
  [0x706]: { kind: "noise", dur: 0.15, vol: 0.65, f0: 900, f1: 350, q: 1.0 },
  [0x707]: { kind: "noise", dur: 0.30, vol: 0.60, f0: 650, f1: 550, q: 0.6 },
  [0x708]: { kind: "sweep", dur: 0.20, vol: 0.60, f0: 800, f1: 300 },
});

// Manually expanded (SFX_DEF above is keyed by number; this index is not
// needed for playback, kept for integrator tests).
const SFX_DEF_NAMES = {};
for (const name of Object.keys(SFX)) {
  const id = SFX[name];
  if (SFX_DEF[id]) SFX_DEF_NAMES[name] = SFX_DEF[id];
}

// One entry per audited trigger (audit §3 rows). sfx = SFX id, gate =
// caller-side firing condition. All RIC pan is 0 except container glass
// positional (audit §1); axle spin + bible pages use playSfxVolPan.
const SFX_TRIGGER_TABLE = Object.freeze({
  ricDoAttackGrunt: { sfx: 0x6F9, gate: "RicDoAttack: rand%6 in {0,1,2} -> 0x6F9/0x6FA/0x6FB, else silent (50%). Use shouldGrunt(Math.random())." },
  whipSwingNormal: { sfx: 0x706, gate: "RicDoAttack whip path, non-poisoned: RIC_WHIP_ATTACK (0x706) + grunt gate above." },
  whipSwingFlame: { sfx: 0x6B5, gate: "RicDoAttack whip path, poisoned: RIC_FLAME_WHIP (0x6B5) instead of 0x706." },
  whipHitConnect: { sfx: 0x705, gate: "Whip segment overlap (HitDetection hitFlags): RIC_WHIP_HIT (0x705), once per segment hit." },
  whipRattle32f: { sfx: 0x602, gate: "Whip exists: WHIP_RATTLE_A (0x602) on aim change, max 1 per 32f; stop on whip death." },
  daggerSpawnSwish: { sfx: 0x60C, gate: "Dagger spawn: WEAPON_SWISH_C (0x60C); crash throw also uses 0x62F appear per §2." },
  daggerWallTink: { sfx: 0x623, gate: "Dagger wall/reflect: RIC_RSTONE_TINK (0x623). Wall-reflect also fires WALL_DEBRIS_B (0x644) per §2/§5 note." },
  axeSpawnSwish: { sfx: 0x60C, gate: "Axe spawn: WEAPON_SWISH_C (0x60C) + spin below." },
  axeSpinVolPan: { sfx: 0x60C, gate: "Axe spin (pl_subweapons.c:98): playSfxVolPan(0x60C, vol-decay, pan 0). Only 2 RIC VolPan sites." },
  flameWhipAppear: { sfx: 0x62F, gate: "Flame-whip enable (audit §2 WEAPON_APPEAR): WEAPON_APPEAR (0x62F) on crash flame-whip entry." },
  holyWaterFirstHit: { sfx: 0x68A, gate: "Holy-water glass first hit only: RIC_HOLY_WATER_ATTACK (0x68A) (vabid-9 arp)." },
  crossThrow: { sfx: 0x69F, gate: "Normal Cross throw only: RIC_CRASH_CROSS (0x69F) (vabid-9 arp). Crash column is CRASH_CROSS." },
  bibleOrbitSwish10f: { sfx: 0x8C3, gate: "Bible orbit: BIBLE_SWISH (0x8C3) 1 per 10f while orbiting." },
  bibleScrapeOrbitEnd: { sfx: 0x6B2, gate: "Bible orbit end: BIBLE_SCRAPE (0x6B2) once." },
  biblePagesVolPan: { sfx: 0x625, gate: "Bible crash pages (319C4.c:593): playSfxVolPan(0x625, vol 0x60, -4/fire, pan 0)." },
  stopwatchAlertSpawn: { sfx: 0x6AD, gate: "Stopwatch spawn: UI_ALERT (0x6AD) once." },
  stopwatchTick6: { sfx: 0x6A1, gate: "Stopwatch: STOPWATCH_TICK (0x6A1) 6 ticks (vabid-9)." },
  stopwatchEndTink: { sfx: 0x6A4, gate: "Stopwatch end: UI_TINK (0x6A4) once (vabid-9)." },
  stopwatchCrashSparkle: { sfx: 0x614, gate: "Stopwatch-crash sparkle: ELECTRICITY (0x614)." },
  reboundSpawnSwish: { sfx: 0x60C, gate: "Rebound spawn: WEAPON_SWISH_C (0x60C)." },
  reboundBounceTink: { sfx: 0x623, gate: "Rebound per-bounce: RIC_RSTONE_TINK (0x623)." },
  reboundCrashTink: { sfx: 0x623, gate: "Rebound-crash beams: RIC_RSTONE_TINK (0x623) per beam." },
  vibhutiSpawnSwish: { sfx: 0x60C, gate: "Vibhuti spawn: WEAPON_SWISH_C (0x60C)." },
  vibhutiCrashSweep8f: { sfx: 0x672, gate: "Vibhuti crash: NOISE_SWEEP_DOWN_A (0x672) 1 per 8f." },
  aguneaSpawnSwish: { sfx: 0x60C, gate: "Agunea spawn: WEAPON_SWISH_C (0x60C)." },
  aguneaStick12f: { sfx: 0x665, gate: "Agunea stick + hold: THUNDER_B (0x665) every 12f if hearts>=5." },
  aguneaCrashThunder: { sfx: 0x665, gate: "Agunea crash: THUNDER_B (0x665) once." },
  crashAxeAppear: { sfx: 0x62F, gate: "Crash axe: WEAPON_APPEAR (0x62F) + TELEPORT_BANG_A + VO_YELL." },
  crashAxeBang: { sfx: 0x635, gate: "Crash axe/beam: TELEPORT_BANG_A (0x635)." },
  crashBeamFireball: { sfx: 0x661, gate: "Crash cross beam: FIREBALL_SHOT_B (0x661)." },
  crashBeamBang: { sfx: 0x636, gate: "Crash beam/explosion: TELEPORT_BANG_B (0x636)." },
  crashCrossAppear: { sfx: 0x62F, gate: "Crash cross: WEAPON_APPEAR (0x62F) + VO_YELL." },
  crashCrossColumn: { sfx: 0x6DF, gate: "Crash cross column: CRASH_CROSS (0x6DF) (vabid-9 arp)." },
  crashBibleBeamAppear: { sfx: 0x62F, gate: "Crash bible/beam: WEAPON_APPEAR (0x62F)." },
  hydroStreaks: { sfx: 0x708, gate: "Hydro streaks: HYDRO_ATTACK (0x708) (params<32 && !&3)." },
  hydroStormYell: { sfx: 0x700, gate: "Hydro crash VO: VO_HYDRO_STORM (0x700), in place of VO_YELL." },
  crashGenericYell: { sfx: 0x6FC, gate: "All crashes except Hydro/Grand Cross: VO_YELL (0x6FC)." },
  grandCrossPainA: { sfx: 0x701, gate: "Grand Cross entry only: VO_PAIN_A (0x701), in place of VO_YELL." },
  hurtPainB: { sfx: 0x702, gate: "Hit branch: VO_PAIN_B (0x702). No dedicated death ID; reuse PAIN per audit." },
  hurtPainC: { sfx: 0x703, gate: "Hit branch: VO_PAIN_C (0x703)." },
  grabPainD: { sfx: 0x704, gate: "Boss-grab only: VO_PAIN_D (0x704)." },
  containerBreakFixed: { sfx: 0x632, gate: "Container break (same tick as positional glass): CONTAINER_BREAK (0x632), fixed vol." },
  containerGlassPositional: { sfx: 0x61D, gate: "Container same tick: GLASS_E (0x61D) playSfxVolPan with e_misc.h:988 pan/vol, only if vol>0." },
  candleHitType1GlassC: { sfx: 0x61B, gate: "RNO0 type1 candle: GLASS_C (0x61B)." },
  candleDefaultPair: { sfx: 0x634, gate: "RNO0 default breakable: CANDLE_HIT (0x634) + WHOOOSH (0x67E) pair (see next key)." },
  candleWhooshDefault: { sfx: 0x67E, gate: "RNO0 default breakable second voice: WHOOOSH (0x67E)." },
  heartPickup: { sfx: 0x67A, gate: "Prize heart/vessel: HEART_PICKUP (0x67A) (vabid-9 arp)." },
  itemPickup: { sfx: 0x67C, gate: "Prize subweapon collect: ITEM_PICKUP (0x67C) (vabid-9 arp)." },
  stompHard: { sfx: 0x647, gate: "Landing hard (unk46-keyed): STOMP_HARD_B (0x647)." },
  stompSoft: { sfx: 0x64B, gate: "Landing soft + slide-kick landing: STOMP_SOFT_A (0x64B)." },
  skidSlide: { sfx: 0x707, gate: "Slide: RIC_SLIDE_SKID (0x707). High jump ATTACK_C + slide SKID per §3." },
  skidDash: { sfx: 0x707, gate: "Blade dash: C+SKID (VO_ATTACK_C + 0x707); dash entry also uses SKID." },
  wallDebrisStun: { sfx: 0x644, gate: "Wall stun: WALL_DEBRIS_B (0x644)." },
  wallRicochet: { sfx: 0x644, gate: "Ricochet debris: WALL_DEBRIS_B (0x644)." },
  metalClangReflect: { sfx: 0x611, gate: "HitDetection reflect (collision.h:311): METAL_CLANG_E (0x611)." },
  highJumpAttackC: { sfx: 0x6FB, gate: "High jump: VO_ATTACK_C (0x6FB) per §3 ('High jump ATTACK_C')." },
  slideKickB: { sfx: 0x6FA, gate: "Slide kick: VO_ATTACK_B (0x6FA) per §3 ('slide-kick B')." },
  crashCrossExplosionBang: { sfx: 0x636, gate: "Cross column/explosion (audit §2 TELEPORT_BANG_B): TELEPORT_BANG_B (0x636)." },
});

// Caller-side grunt gate (audit §2 + §3). rand01 in [0,1) (Math.random()).
// rand%6 in {0,1,2} = 50% voiced; caller picks A/B/C via gruntIdFor.
function shouldGrunt(rand01) {
  const r = typeof rand01 === "number" && isFinite(rand01) ? rand01 : 0;
  const clamped = r < 0 ? 0 : r >= 1 ? 0.999999 : r;
  return Math.floor(clamped * 6) < 3;
}
function gruntIdFor(rand01) {
  const r = typeof rand01 === "number" && isFinite(rand01) ? rand01 : 0;
  const clamped = r < 0 ? 0 : r >= 1 ? 0.999999 : r;
  const b = Math.floor(clamped * 6);
  if (b === 0) return SFX.VO_ATTACK_A;
  if (b === 1) return SFX.VO_ATTACK_B;
  if (b === 2) return SFX.VO_ATTACK_C;
  return null;
}
function clampVolPan(vol, pan) {
  let v = typeof vol === "number" ? vol : 0xFFFF;
  let pn = typeof pan === "number" ? pan : 0;
  if (!isFinite(v)) v = 0xFFFF;
  if (!isFinite(pn)) pn = 0;
  v = v & 0x7F;
  if (pn > 8) pn = 8;
  if (pn < -8) pn = -8;
  return { vol: v / 127, pan: pn / 8 };
}

function createSfxEngine() {
  let ctx = null;
  let master = null;
  let noiseBuf = null;
  let muted = false;
  let enabled = true;
  const active = new Set();
  const samples = new Map();
  let samplesPromise = null;
  const SAMPLE_BASE = "./assets/sfx_samples/";
  const audioEls = new Map();
  function buildAudioEls(urlBase) {
    // file:// cannot fetch() WAVs for decodeAudioData (CORS null origin),
    // but <audio> playback works. Build one element per ID as fallback.
    let n = 0;
    try {
      if (typeof window === "undefined" || !window.Audio) return 0;
      for (const id of Object.values(SFX)) {
        try {
          const el = new window.Audio(urlBase + "sfx_0x" + id.toString(16).toUpperCase() + ".wav");
          el.preload = "auto";
          audioEls.set(id, el);
          n++;
        } catch (e) { /* skip */ }
      }
    } catch (e) { /* headless */ }
    return n;
  }
  function loadSamples(base) {
    if (samplesPromise) return samplesPromise;
    const urlBase = base || SAMPLE_BASE;
    const ids = Object.values(SFX);
    const elsCount = buildAudioEls(urlBase);
    samplesPromise = (async () => {
      try {
        if (typeof fetch !== "function") {
          try { console.warn("[sfx] fetch unavailable — using <audio> elements (" + elsCount + ")"); } catch (e) { void e; }
          return 0;
        }
        const c = ensureCtx();
        if (!c) return 0;
        let loaded = 0;
        for (const id of ids) {
          try {
            const name = "sfx_0x" + id.toString(16).toUpperCase() + ".wav";
            const res = await fetch(urlBase + name);
            if (!res || !res.ok) continue;
            const buf = await res.arrayBuffer();
            const decoded = await new Promise((resolve, reject) => {
              try {
                const p = c.decodeAudioData(buf, resolve, reject);
                if (p && typeof p.then === "function") p.then(resolve, reject);
              } catch (e) { reject(e); }
            });
            samples.set(id, decoded);
            loaded++;
          } catch (e) { /* per-file: audio element fallback remains */ }
        }
        try { console.log("[sfx] samples decoded " + loaded + "/" + ids.length + ", audio els " + elsCount + (loaded === 0 ? " — serving from file://? use http.server" : "")); } catch (e) { void e; }
        return loaded;
      } catch (e) { return 0; }
    })();
    return samplesPromise;
  }
  function playSample(id, vol, pan) {
    const buf = samples.get(id);
    if (buf && ctx) {
      try {
        const src = ctx.createBufferSource();
        src.buffer = buf;
        const g = ctx.createGain();
        g.gain.value = Math.max(0.0001, Math.min(1, vol));
        src.connect(g); route(g, pan);
        src.start();
        track(src);
        return true;
      } catch (e) { /* fall through to element */ }
    }
    const el = audioEls.get(id);
    if (el) {
      try {
        el.currentTime = 0;
        el.volume = Math.max(0, Math.min(1, vol));
        const p = el.play();
        if (p && typeof p.catch === "function") p.catch(() => {});
        return true;
      } catch (e) { return false; }
    }
    return false;
  }

  function audioCtor() {
    if (typeof window !== "undefined" && window && window.AudioContext) return window.AudioContext;
    if (typeof AudioContext !== "undefined" && AudioContext) return AudioContext;
    if (typeof window !== "undefined" && window && window.webkitAudioContext) return window.webkitAudioContext;
    if (typeof webkitAudioContext !== "undefined" && webkitAudioContext) return webkitAudioContext;
    return null;
  }
  function ensureCtx() {
    if (ctx) return ctx;
    const AC = audioCtor();
    if (!AC) return null;
    try {
      ctx = new AC();
    } catch (e) { ctx = null; return null; }
    try {
      master = ctx.createGain();
      master.gain.value = muted ? 0 : 1;
      master.connect(ctx.destination);
    } catch (e) { /* gain fallback: keep ctx usable */ }
    try {
      const len = Math.floor(ctx.sampleRate * 1);
      noiseBuf = ctx.createBuffer(1, len, ctx.sampleRate);
      const d = noiseBuf.getChannelData(0);
      for (let i = 0; i < len; i++) d[i] = Math.random() * 2 - 1;
    } catch (e) { noiseBuf = null; }
    return ctx;
  }
  function unlock() {
    const c = ensureCtx();
    if (c && c.state === "suspended") { try { const p = c.resume(); if (p && p.catch) p.catch(() => {}); } catch (e) { /* ignore */ } }
    return !!c;
  }
  function track(node) {
    active.add(node);
    if (node && node.onended !== null) {
      const prev = node.onended;
      node.onended = function () { active.delete(node); if (typeof prev === "function") prev(); };
    } else if (node && typeof node.addEventListener === "function") {
      node.addEventListener("ended", () => active.delete(node));
    }
  }
  function route(gainNode, pan) {
    if (!master) { if (gainNode) gainNode.connect(ctx.destination); return gainNode; }
    if (gainNode && typeof ctx.createStereoPanner === "function" && pan !== 0) {
      const panner = ctx.createStereoPanner();
      panner.pan.value = Math.max(-1, Math.min(1, pan));
      gainNode.connect(panner);
      panner.connect(master);
      track(panner);
    } else if (gainNode) {
      gainNode.connect(master);
    }
    return gainNode;
  }
  function env(gain, t0, dur, peak) {
    gain.gain.setValueAtTime(0.0001, t0);
    gain.gain.linearRampToValueAtTime(Math.max(0.0001, peak), t0 + 0.005);
    gain.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  }
  function stopNode(node) {
    try { if (node && typeof node.stop === "function") node.stop(); } catch (e) { /* already stopped */ }
    try { if (node && typeof node.disconnect === "function") node.disconnect(); } catch (e) { /* ignore */ }
  }

  function playNoise(def, vol, pan) {
    const t0 = ctx.currentTime;
    const dur = def.dur;
    const peak = def.vol * vol;
    if (!noiseBuf) return;
    const src = ctx.createBufferSource();
    src.buffer = noiseBuf;
    src.loop = true;
    const filt = ctx.createBiquadFilter();
    filt.type = "bandpass";
    filt.Q.value = def.q || 1;
    filt.frequency.setValueAtTime(def.f0 || 1200, t0);
    filt.frequency.exponentialRampToValueAtTime(Math.max(40, def.f1 || def.f0 || 1200), t0 + dur);
    const g = ctx.createGain();
    env(g, t0, dur, peak);
    src.connect(filt); filt.connect(g); route(g, pan);
    src.start(t0); src.stop(t0 + dur + 0.05);
    track(src);
    if (typeof def.blipHz === "number") playBlipAt(def.blipHz, dur * 0.5, peak * 0.5, pan, t0);
    if (typeof def.sweepHz === "number") playSweepAt(def.sweepHz * 0.6, def.sweepHz, dur * 0.8, peak * 0.35, pan, t0, "sawtooth");
  }
  function playBlipAt(hz, dur, peak, pan, t0) {
    const osc = ctx.createOscillator();
    osc.type = "sine";
    osc.frequency.value = hz;
    const g = ctx.createGain();
    env(g, t0, dur, peak);
    osc.connect(g); route(g, pan);
    osc.start(t0); osc.stop(t0 + dur + 0.05);
    track(osc);
  }
  function playBlip(def, vol, pan) {
    const t0 = ctx.currentTime;
    const dur = def.dur;
    const peak = def.vol * vol;
    const hz = def.hz || 1000;
    const osc = ctx.createOscillator();
    osc.type = def.type || "sine";
    osc.frequency.setValueAtTime(hz, t0);
    if (def.slideTo) osc.frequency.exponentialRampToValueAtTime(def.slideTo, t0 + dur);
    const g = ctx.createGain();
    env(g, t0, dur, peak);
    osc.connect(g); route(g, pan);
    osc.start(t0); osc.stop(t0 + dur + 0.05);
    track(osc);
  }
  function playSweepAt(f0, f1, dur, peak, pan, t0, type) {
    const osc = ctx.createOscillator();
    osc.type = type || "sawtooth";
    osc.frequency.setValueAtTime(Math.max(20, f0), t0);
    osc.frequency.exponentialRampToValueAtTime(Math.max(20, f1), t0 + dur);
    const g = ctx.createGain();
    env(g, t0, dur, peak);
    osc.connect(g); route(g, pan);
    osc.start(t0); osc.stop(t0 + dur + 0.05);
    track(osc);
  }
  function playSweep(def, vol, pan) {
    playSweepAt(def.f0 || 200, def.f1 || 800, def.dur, def.vol * vol, pan, ctx.currentTime, "sawtooth");
    if (def.noiseFloor && noiseBuf) {
      const t0 = ctx.currentTime;
      const src = ctx.createBufferSource();
      src.buffer = noiseBuf; src.loop = true;
      const filt = ctx.createBiquadFilter();
      filt.type = "lowpass";
      filt.frequency.value = 400;
      const g = ctx.createGain();
      env(g, t0, def.dur, def.noiseFloor * vol * 0.4);
      src.connect(filt); filt.connect(g); route(g, pan);
      src.start(t0); src.stop(t0 + def.dur + 0.05);
      track(src);
    }
  }
  function playSub(def, vol, pan) {
    const t0 = ctx.currentTime;
    const osc = ctx.createOscillator();
    osc.type = "sine";
    osc.frequency.setValueAtTime(Math.max(20, def.f0 || 120), t0);
    osc.frequency.exponentialRampToValueAtTime(Math.max(20, def.f1 || 40), t0 + def.dur);
    const g = ctx.createGain();
    env(g, t0, def.dur, def.vol * vol);
    osc.connect(g); route(g, pan);
    osc.start(t0); osc.stop(t0 + def.dur + 0.05);
    track(osc);
  }
  function playArp(def, vol, pan) {
    const notes = def.notes && def.notes.length ? def.notes : [880];
    const noteDur = Math.max(0.02, def.dur / notes.length);
    const t0 = ctx.currentTime;
    for (let i = 0; i < notes.length; i++) {
      const osc = ctx.createOscillator();
      osc.type = def.type || "sine";
      osc.frequency.value = notes[i];
      const g = ctx.createGain();
      const start = t0 + i * noteDur;
      env(g, start, noteDur + 0.02, def.vol * vol * (i === notes.length - 1 ? 1 : 0.85));
      osc.connect(g); route(g, pan);
      osc.start(start); osc.stop(start + noteDur + 0.06);
      track(osc);
    }
  }
  function playGrunt(def, vol, pan) {
    const t0 = ctx.currentTime;
    const dur = def.dur;
    const f0 = def.f0 || 150;
    // Formant-ish: saw + triangle detuned through lowpass (formant).
    const osc1 = ctx.createOscillator();
    osc1.type = "sawtooth";
    osc1.frequency.setValueAtTime(f0, t0);
    osc1.frequency.exponentialRampToValueAtTime(Math.max(40, f0 * 0.6), t0 + dur);
    const osc2 = ctx.createOscillator();
    osc2.type = "triangle";
    osc2.frequency.setValueAtTime(f0 * 1.02, t0);
    osc2.frequency.exponentialRampToValueAtTime(Math.max(40, f0 * 0.62), t0 + dur);
    const filt = ctx.createBiquadFilter();
    filt.type = "lowpass";
    filt.frequency.value = def.formant || 1000;
    filt.Q.value = 2;
    const g = ctx.createGain();
    env(g, t0, dur, def.vol * vol);
    osc1.connect(filt); osc2.connect(filt); filt.connect(g); route(g, pan);
    osc1.start(t0); osc2.start(t0);
    osc1.stop(t0 + dur + 0.05); osc2.stop(t0 + dur + 0.05);
    track(osc1); track(osc2);
  }

  function playSfxVolPan(id, vol, pan) {
    if (!enabled || muted) return false;
    const def = SFX_DEF[id];
    if (!def) return false; // unknown id: no-op pass-through (headless + stray ids)
    const c = ensureCtx();
    if (!c) return false;
    if (c.state === "suspended") { try { const p = c.resume(); if (p && p.catch) p.catch(() => {}); } catch (e) { /* ignore */ } }
    const vp = clampVolPan(vol, pan);
    if (playSample(id, vp.vol, vp.pan)) return true;
    const k = def.kind;
    if (k === "noise") playNoise(def, vp.vol, vp.pan);
    else if (k === "blip") playBlip(def, vp.vol, vp.pan);
    else if (k === "sweep") playSweep(def, vp.vol, vp.pan);
    else if (k === "sub") playSub(def, vp.vol, vp.pan);
    else if (k === "arp") playArp(def, vp.vol, vp.pan);
    else if (k === "grunt") playGrunt(def, vp.vol, vp.pan);
    else return false;
    return true;
  }
  function playSfx(id) { return playSfxVolPan(id, 0xFFFF, 0); }

  function sfxSilenceAll() {
    if (!ctx) { active.clear(); return; }
    for (const n of active) { try { stopNode(n); } catch (e) { /* ignore */ } }
    active.clear();
  }
  function setMuted(b) {
    muted = !!b;
    if (master) { try { master.gain.value = muted ? 0 : 1; } catch (e) { /* ignore */ } }
  }
  function setEnabled(b) {
    enabled = !!b;
    if (!enabled) sfxSilenceAll();
  }

  return { playSfx, playSfxVolPan, sfxSilenceAll, setMuted, setEnabled, unlock, loadSamples, isMuted: () => muted, isEnabled: () => enabled };
}

// Browser global (classic <script>) without document access; Node uses
// module.exports below. globalThis is distinct from "window" but lets a
// later script tag read `createSfxEngine` even when bundled.
if (typeof globalThis !== "undefined") {
  try { globalThis.SFX = SFX; globalThis.SFX_TRIGGER_TABLE = SFX_TRIGGER_TABLE; globalThis.createSfxEngine = createSfxEngine; globalThis.shouldGrunt = shouldGrunt; } catch (e) { /* ignore */ }
}
if (typeof module !== "undefined" && module.exports) {
  module.exports = { SFX, SFX_START, SFX_LAST, SFX_DEF, SFX_DEF_NAMES, SFX_TRIGGER_TABLE, createSfxEngine, shouldGrunt, gruntIdFor, clampVolPan };
}
