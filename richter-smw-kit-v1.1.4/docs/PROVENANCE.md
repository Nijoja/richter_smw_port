# Provenance — where everything comes from

v1.1.4 is a **source-only, bring-your-own-media** kit for Windows and Linux.
v1.1.4 is built on v1.1.3 (Linux zlib-ng PNG pixel verification: PNG assets
whose compressed DEFLATE bytes differ by zlib implementation are accepted
when their decoded RGBA8 pixels match `tools/sotn-pack/data/png_rgba.json`)
and v1.1.2's input handling. v1.1.4 changes gameplay code only:
surface-grounded underwater crouch (water input shaping in `game/src/richter_step.c`) and
native item-crash invincibility frames (`PL_T_INVINCIBLE` mirror in
`game/src/richter_step.c`, `game/src/rich_blink.c`, and the Richter hit gate
in `game/src/smw_00.c`). Extraction, generators, generated files, asset pins
and launchers are unchanged from v1.1.3; the Windows `smw.exe` pin is now
batch 34.
This page maps every artifact that appears after setup back to its source, so
you can verify the boundary yourself.

## Shipped in the kit (source only)

| Path | What it is | Origin / license |
|---|---|---|
| `game/src`, `game/smb1`, `game/smbll` | Handwritten C/H engine + Richter port logic (16 generated files excluded) | snesrev SMW (MIT + Opus, see `LICENSES/snesrev-MIT-Opus.txt`) + AGPL Richter port (`LICENSES/session18-ATTRIBUTION.md`) |
| `game/assets` (`restool.py`, `compile_resources.py`, `util.py`) | SMW asset extraction from your ROM | snesrev SMW, MIT + Opus |
| `game/third_party` | TCC 0.9.27, SDL2 2.28.1 (headers + `lib/x64/SDL2.dll`), gl_core 3.1, stb_image (Windows build uses TCC + bundled SDL2; Linux ignores TCC and uses system SDL2) | Each under its own license — see `LICENSES/NOTICE.md` |
| `game/smw.ini` | Pristine default config | snesrev SMW |
| `game/build_port.bat` | Windows port-only TCC build (always `-DRICHTER_PORT=1`) | This kit |
| `game/build_port.sh` | Linux port-only native build (system compiler + SDL2, always `-DRICHTER_PORT=1`) | This kit |
| `tools/sotn-pack` | Session-pack source skeleton: `pack.json`, `data/*.json`, `runtime/*.js`, `tools/*.cjs|*.py` (no `pack-bundle.js`, no assets). `data/png_rgba.json` holds the canonical RGBA8 pixel digest of each of the 363 PNG assets (hash-only; no pixels/art) used for the cross-zlib PNG check | AGPL-3.0-or-later |
| `tools/ref/hud-demo-engine.js` | Behavioral engine reference used by combat/table generators | AGPL-3.0-or-later |
| `tools/gen/*.py` | Deterministic generators: extracted pack → C/H | AGPL-3.0-or-later |
| `tools/forge.py`, `*.cmd`, `*.sh`, `tools/launcher/` | Setup pipeline + launcher (Windows and Linux) | AGPL-3.0-or-later |
| `tools/expected/*.json` | Pinned hashes (below) | This kit |
| `LICENSE`, `LICENSES/` | License texts + attribution | — |

## Generated locally by setup (never shipped)

| Artifact | Produced by | From |
|---|---|---|
| `work/sotn-pack/` (pack + `assets/`, `data/`) | `node tools/sotn-pack/tools/rebuild-assets.cjs --disc-only --no-bundle` | **Your** SotN USA disc dump: Track 1 `.bin` (or the Track 1 data track auto-selected from `.cue` + `.bin` files, or a cooked `.iso`). Pinned Track 1 SHA-256 in `tools/expected/artifacts.json`: `ce01203a…d8d7c`, 538,655,040 bytes; mismatch = warning |
| 30 × `sfx_0x<ID>.wav` | Copied from `<pack>/assets/sfx_samples/` and validated per-file | Your extracted pack (`tools/expected/sfx_ids.json`) |
| `rich_agunea_math_tables.h`, `gte_exact_tables.h` | `tools/gen/gen_engine_tables.py` (first — others depend on it) | Your pack + `tools/ref/hud-demo-engine.js` |
| `richter_atlas.c/.h`, `richter_anim.c/.h`, `richter_combat.c/.h` | `build_atlas.py` / `build_anim.py` / `combat_emit.py` (unwrapped `.c`; pipeline wraps in `#ifdef RICHTER_PORT … #endif`, 47 bytes) | Your pack (+ engine for combat) |
| `rich_whip_sprites.c/.h` | `gen_tiles.py` | Your pack |
| `rich_subweapon_art.c/.h` | `gen_subweapon_tiles.py` | Your pack |
| `rich_gc_beam_art.c/.h` | `gen_gc_beam_tiles.py` (needs subweapon art `.c`, math tables `.h`, `game/src/`) | Your pack |
| `rich_holy_extra_art.c/.h` | `gen_holy_extra_art.py` | Your pack |
| `run-stage/smw.sfc` | Normalized copy of your ROM (512-byte copier header stripped if present) | Your SMW ROM (pinned: 524,288 bytes, SHA-1 `6b47bb75d16514b6a476aa0c73a683a2a4c18765`) |
| `run-stage/smw_assets.dat` | `python assets/restool.py -r smw.sfc` (cwd = run-stage) | Your ROM (pinned SHA-256 `86274eb4…cc6b6e`) |
| `run-stage/smw.exe` (Windows) | `build_port.bat port` (bundled TCC + SDL2) | Generated sources + `game/src` (v1.1.1 damage rule in `smw_00.c`; v1.1.4 surface-grounded underwater crouch + item-crash i-frames in `richter_step.c`, `rich_blink.c`, `smw_00.c`; pinned batch-34 SHA-256 `592aae9c…0aedb1`; `--strict` makes a mismatch fatal, default warns) |
| `run-stage/smw` (Linux) | `build_port.sh port` (system C compiler + system SDL2 >= 2.0.14) | Generated sources; ELF hash varies by distro/toolchain and is recorded in `run/kit-build.json` but not pinned |
| `run/kit-build.json`, `run/SHA256SUMS.txt` | Written by `forge.py` at promote time | Build record for your `run/` (`platform`, `exe`, hashes) |

All 16 generated files must byte-match `tools/expected/generated.sha256.json`
after wrapping; setup fails (leaving any existing `run/` untouched) otherwise.
Extracted assets are verified against `work/sotn-pack/data/assets.json`:
WAVs/binaries must match recorded bytes + SHA-256 exactly; PNGs pass on an
exact byte match, or — when the host zlib/encoder produces a different (still
valid) DEFLATE stream — on an exact match of the decoded 8-bit RGBA pixels
against `work/sotn-pack/data/png_rgba.json` (missing/garbled pixel digests or
any pixel difference are failures). Nothing downstream reads PNG compressed
bytes; the generators decode pixels, so on Linux the same generated-file pins
are always enforced; only the final ELF hash is unpinned because it depends
on the host compiler, libc, and SDL2 build.

## Manifest

`manifest.json` at the kit root lists every shipped file with relative path,
byte count, and SHA-256 (excluding itself and transient `work/`, `run/`,
`logs/`). Regenerate/check with:

```
python tools/forge.py manifest --write
python tools/forge.py manifest --check
```

The manifest is verified by `doctor`; mismatches are reported as warnings
before setup and as part of the package self-check.
