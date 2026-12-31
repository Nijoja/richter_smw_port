# Attribution and Provenance

> This file is part of the public provenance record. It is intentionally
> explicit about what is original, what is ported, and what is Konami's data.

## 1. Castlevania: Symphony of the Night (Konami)

**Castlevania: Symphony of the Night** and all of its data, characters,
sprites, palettes, audio, text and stage assets are © Konami.

- The **public/source-only distribution contains no Konami game data**.
- Do not redistribute `assets/**` or `runtime/pack-bundle.js`; the bundle embeds
  PNG data URIs and both binary packs.
- You must own the game and extract the assets from your own disc. The private
  local pack is for personal use with an owned copy.
- No ROM, BIOS, ISO, cue sheet or save-state is included in this project.

## 2. Two behavioral references — decomp and recomp

This project's engine is a JavaScript port of behavior documented by **two
separate community projects**. They are credited as distinct sources because
they contributed different kinds of evidence; neither is treated as the sole
origin, and neither should feel uncredited:

| Source | Role in this project | Code included? | Terms |
|---|---|---|---|
| **sotn-decomp** | Primary source-level reference: control flow, formulas, struct/table values, per-tick cadence | No C copied verbatim; the JS engine is a derivative port of its logic and transcribed tables | **AGPL-3.0-or-later**; Copyright (C) 2024 Luciano Ciccariello and all contributors |
| **SymphonyRecomp** (BlackLabelHQ) | Second behavioral reference: native timing/behavior comparison, used as a local oracle while porting | **No code included**; used only to observe behavior | Its own repository terms apply; it explicitly rejects AI-generated PRs/issues; this project is not affiliated and does not submit to it |

### 2.1 sotn-decomp — source-level reference

- **sotn-decomp** — a matching decompilation of the US PS1 release
  `SLUS-00067` (plus HD/PSP/Saturn variants upstream).
- Repository: <https://github.com/Xeeynamo/sotn-decomp>
- Copyright (C) 2024 **Luciano Ciccariello and all contributors**.
- License: **GNU Affero General Public License v3.0 or later**
  (`AGPL-3.0-or-later`). The full text is in `LICENSE`.

Key upstream areas used as the behavioral/table reference:

| Area | Files |
|---|---|
| Richter player logic | `src/ric/pl_main.c`, `pl_steps.c`, `pl_setstep.c`, `pl_utils.c`, `pl_whip.c`, `pl_subweapons.c`, `pl_subweapon_holywater.c`, `pl_blueprints.c`, `pl_collision.c` |
| Renderer / GPU boundary | `src/dra/4DA70.c`, `src/dra/4B758.c`, `src/dra/5087C.c`, `src/dra/624DC.c`, `src/dra/319C4.c`, `src/dra/d_37d8.c`, `include/psxsdk/libgpu.h` |
| Shared types / tables | `include/game.h` |
| Stage / collision | `src/st/collision.h`, `src/st/e_subweapon_container.h` |

**What is copied, precisely:**

- **No C source is copied verbatim.** The engine is JavaScript, generated from
  this project's own `session11/pack-engine-merged.js` via
  `tools/port-engine.cjs`. There are no `#include` directives, no `Entity*`
  declarations, and no literal C blocks; the `->` occurrences in the engine are
  comments/strings, not code.
- **Control flow, formulas and constants are ported** function by function.
  The engine carries ~260 `pl_*.c` references and ~348 `.c:<line>` citations so
  each behavior can be traced to its upstream anchor.
- **Data tables are transcribed**, e.g. `D_80154FBC` (24×10 blink rows),
  `D_80154D00` (BP_EMBERS variant 0), animation frame arrays, hitbox and
  subweapon tables, and `gte_trig.json` from the US libgte trig tables. These
  are factual game/decomp data, not original authorship.
- **Because the port is a derivative work of the AGPL-3.0-or-later
  decompilation, `runtime/engine.js` and the derived data are distributed under
  `AGPL-3.0-or-later`.** The `SPDX-License-Identifier` header is in the engine.

This is legitimate use of an open-source matching decompilation, not plagiarism
of a third-party mod. It does require the AGPL notice and source offer when the
engine is distributed.

### 2.2 SymphonyRecomp — second behavioral reference

**SymphonyRecomp** (BlackLabelHQ) is the second behavioral reference. It was
used locally to compare native timing and behavior while porting; **no code
from SymphonyRecomp is included, vendored, or translated.** It is credited
because its behavior informed the port, not because its source was copied.

- Its README states that the project is human-written and that AI-generated
  PRs/issues are rejected and can lead to a ban.
- This project is **not affiliated** with SymphonyRecomp and **does not submit**
  to it. Do not send AI-generated PRs there on this project's behalf.
- If you reuse this project's code, credit both references as this file does:
  `sotn-decomp` for source-level logic/tables, SymphonyRecomp for the second
  behavioral comparison.

**Credit balance.** `sotn-decomp` is the source-level reference (and the AGPL
obligation); SymphonyRecomp is the independent behavior/timing reference. Both
are named so neither is erased by the other. No third-party code is vendored.

## 3. PSX hardware documentation

GPU blend modes (ABR 0–3), CLUT/STP semantics, GTE and SPU behavior were
implemented from the public PSX hardware reference:

- **psx-spx** (nocash) — <https://psx-spx.consoledev.net/>
- Sony PSX SDK headers as transcribed in `sotn-decomp` (`include/psxsdk/*`).

These are documentation references; no third-party code is vendored.

## 4. Oracles (not distributed)

- **BizHawk 2.11.1** — headed native framebuffer/TSV captures
  (<https://github.com/TASEmulators/BizHawk>).
- **Mozilla Firefox** — headed `file://`/HTTP pixel captures.
- **SymphonyRecomp** (BlackLabelHQ) — second behavioral reference and local
  oracle; see §2.2. **No code from SymphonyRecomp is included.** Its README
  rejects AI-generated PRs/issues; this project is not affiliated and does not
  submit to it.

## 5. This project's original work

Original to this lab:

- the pack format (`pack.json`, `data/*.json`, `runtime/pack-loader.js`),
- the browser engine architecture and the JS port itself,
- `runtime/psx-raster.js` (5-bit framebuffer/ABR raster),
- `runtime/scene5.js`, `runtime/player-draw.js`, `runtime/audio.js`,
- the extraction/verification toolchain (`tools/*`),
- the demo, the test suites, the capture harnesses and the documentation.

The asset **pixels** are Konami's; the **repacking format** and the extraction
tooling are this project's.

## 6. AI assistance disclosure

This work was produced with AI coding agents under human orchestration and
review. The project's own standard is that a claim is not accepted because a
model said it:

- every fix has a failing-first test and a measured pass count;
- hashes and byte counts are measured with `Get-FileHash` /
  `Get-ChildItem -Recurse`;
- native behavior is checked against BizHawk/TSV or decomp, not guessed;
- reverts are byte-exact and documented.

No third-party source code was copied. If you are uncomfortable with
AI-assisted work, the provenance and evidence chain is provided so you can
judge the result rather than the process.

## 7. Distribution rule (short version)

| Artifact | Public? | Contains Konami data? | License |
|---|---|---|---|
| `runtime/engine.js` + `data/` + `tools/` + docs | **Yes** | Data tables only, no asset bytes | AGPL-3.0-or-later |
| `assets/**` | **No** | **Yes** (verbatim/repacked game data) | Konami, not licensed here |
| `runtime/pack-bundle.js` | **No** | **Yes** (363 PNGs + binaries embedded) | Konami data inside |
| Private/local full pack | Keep local | Yes | Personal use only |

If in doubt: publish the engine, data, tools and docs; let each user extract
from their own disc. That is the same norm `sotn-decomp` follows.
