# Richter SMW Kit v1.1.4 — source-only, bring-your-own-media

A source-only **Windows + Linux** kit that builds a playable Richter-in-SMW
port (`smw.exe` on Windows, `smw` on Linux) **entirely from your own game
media**. Nothing proprietary ships in this package: no SotN disc data, no SMW
ROM, no prebuilt executable, no prebuilt asset pack, no extracted audio or
art. Setup extracts and generates everything locally, verifies pinned hashes,
and only then writes `run/`.

v1.1.0 added native Linux x86_64 support. v1.1.1 added the damage-rule fix:
in every room (normal, water, and boss), a hit when Richter has a subweapon
equipped drops that subweapon (recoverable) and leaves him alive, while a hit
with no subweapon equipped kills him. The Windows `smw.exe` was pinned as
batch 33 for v1.1.1–v1.1.3; v1.1.4 pins batch 34.

**v1.1.2** was an input-handling and diagnostics update: multi-track SotN
dumps (`.cue` + Track 1 data `.bin` + Track 2 audio `.bin`) and PlayStation
BIOS files (`SCPH1001.BIN`) no longer cause an ambiguous "multiple .bin
files" failure: setup selects the data track, ignores audio tracks and BIOS
files, and prints what it chose. It also gives specific errors when a
`.cue`/`.bin` disc image or BIOS was supplied where the SNES `.sfc`/`.smc`
ROM belongs, and Windows `setup.cmd`/`play.cmd`/`doctor.cmd`/`launch.cmd`
propagate the real exit code.

**v1.1.3 is a Linux extraction fix on top of v1.1.2 — no game-code changes;
Windows `smw.exe` remains the pinned batch-33 build.** On Linux distros
whose system zlib is zlib-ng (Fedora 40+ and others), regenerating the 241
pose/arm/whip PNGs produces valid PNGs with the same pixels but different
DEFLATE bytes, so v1.1.1/v1.1.2's byte-exact asset check failed with
`FAIL size mismatch` / `FAIL sha256 mismatch` on `assets/poses/pose_*.png`
and aborted setup. v1.1.3 verifies PNGs by decoded RGBA8 pixels
(`data/png_rgba.json`) when the bytes differ, while still requiring
byte-exact files whenever the recorded bytes match (all assets on
Windows/Debian/Ubuntu, and all WAVs/binaries everywhere). Generated C/H
pins are unchanged and still enforced.

**v1.1.4 is a gameplay-fix release on top of v1.1.3 — the first game-code
changes since v1.1.1; Windows `smw.exe` is pinned as batch 34.** Extraction,
generation, generated-file pins, asset pins and launchers are unchanged from
v1.1.3. Two fixes (both player-confirmed):
- **Crouch underwater (on a surface only):** holding Down while standing on
  a surface in water (e.g. the floor of a water room) now enters the crouch
  stance, and crouch-whip (Down + attack) and crouch subweapon
  (Down + Up + attack) work there. While swimming freely in open water Down
  stays stripped (no mid-water crouch). Vanilla swim motion/collision still
  owns movement; slide/blade dash/high jump/crash still stay off in true
  water.
- **Item-crash invincibility frames:** item crashes now grant the native
  SotN invincibility window. Every crash state refreshes 16 frames per tick
  and the pinwheel crash flashes (Hydro Storm, Bible, Stopwatch, Rebound,
  Vibhuti, Agunea) refresh 10 while Richter is flashing, so enemy contact
  during a crash/flash is ignored — no hurt animation, no subweapon drop,
  no death. The crash-state refresh covers all item crashes (Flame Whip,
  Dagger, Axe, Grand Cross, Cross, Bible, Stopwatch, Rebound, Vibhuti,
  Agunea, Hydro Storm); the pinwheel flashes (Hydro Storm, Bible, Stopwatch,
  Rebound, Vibhuti, Agunea) additionally refresh 10 frames per tick for as
  long as the flash is alive, which extends the invincibility while Richter
  is flashing. The row-2 flashes (Dagger/Axe/Grand Cross) have no extra
  blink refresh, as in SotN. After the crash/flash ends the remaining frames
  count down (at most 15 ticks), then the normal damage rule applies again.
  (Native High Jump's 4-frame refresh is not included.)

## Quickstart

1. Unzip the kit somewhere with an **ASCII path** if you can
   (e.g. `C:\smw-kit\` or `/home/you/smw-kit/`) — some older Windows
   toolchain pieces dislike non-ASCII paths.
2. Drop your own media into `inputs/`:
   - **Castlevania: Symphony of the Night (USA) disc dump** — either the
     raw Track 1 `.bin` on its own, or the whole dump: the `.cue` plus its
     Track 1 data `.bin` and any Track 2 audio `.bin`. Setup finds the
     ISO 9660 data track automatically and ignores audio tracks and a
     PlayStation BIOS (`SCPH1001.BIN` etc. — **not needed**). You can also
     pass `--disc PATH` with a `.bin` or the dump's `.cue` (resolved to its
     Track 01 image).
   - **Super Mario World (USA) SNES ROM** — `.sfc` or `.smc` (524,288 bytes,
     or 524,800 with the 512-byte copier header, which is stripped
     automatically). This is a **Super Nintendo** file, not a PlayStation
     `.cue`/`.bin` disc image; if it is inside a `.zip`/`.7z` archive,
     extract it first.

   Extensions are matched case-insensitively. Setup prints what it selected
   and what it ignored. If several ROMs are in `inputs/`, the one matching
   the pinned US ROM is used; if several disc data images are present, pass
   `--disc` (the `.cue` or Track 1 `.bin`). `--rom PATH` overrides ROM
   auto-detection.
3. Install the prerequisites for your OS (below).
4. Run setup:
   - **Windows:** double-click **`setup.cmd`** (or run it from a terminal).
   - **Linux:** `./setup.sh` (if the execute bit was lost while copying,
     run `sh setup.sh`).
   Setup takes a few minutes.
5. Play:
   - **Windows:** double-click **`play.cmd`**.
   - **Linux:** `./play.sh` (or `sh play.sh`).

That's it. Re-running setup later rebuilds from scratch and preserves your
`run/saves/` and any edits you made to `run/smw.ini`; the previous build is
backed up under `work/backups/`.

`START-HERE.txt` is the one-screen version of this.

## Requirements

### Windows 10/11 x64

- **Python 3.11+** with Pillow and numpy:
  ```
  py -m pip install -r requirements.txt
  ```
  (pinned: Pillow 12.1.1, numpy 2.4.2 — the versions this kit was built with)
- **Node.js 20+** on PATH (24 tested). No `npm` packages are needed or used.
- **No compiler install needed**: TCC 0.9.27 and SDL2 2.28.1 headers/libs/DLL
  are bundled under `game\third_party\`.

> **Antivirus warning:** the Windows kit bundles a compiler (`tcc.exe`) and
> builds an unsigned `smw.exe` locally. Some antivirus tools quarantine
> unsigned executables or the compiler itself. If files vanish after unzip,
> allowlist the kit folder (or restore the quarantined files) and re-extract.
> See `docs/TROUBLESHOOTING.md`.

### Linux x86_64

- **Python 3.11+** with Pillow and numpy:
  ```
  python3 -m pip install -r requirements.txt
  ```
  If your distro marks the system Python as externally managed (PEP 668),
  use a virtual environment instead:
  ```
  python3 -m venv .venv
  . .venv/bin/activate
  python -m pip install -r requirements.txt
  ```
  Then run `./setup.sh` / `./play.sh` from that same activated shell.
- **Node.js 20+** on PATH (24 tested). No `npm` packages are needed or used.
  Install a current Node from NodeSource or nvm if your distro packages an
  older version.
- **C compiler** (`gcc` or `clang`; `cc` preferred) — e.g. `build-essential`
  on Debian/Ubuntu.
- **SDL2 development files, version 2.0.14 or newer** (2.24+ recommended),
  with `pkg-config` or `sdl2-config`. Debian/Ubuntu: `libsdl2-dev`; Fedora:
  `SDL2-devel`; Arch: `sdl2`. The game links dynamically against your
  system SDL2 at runtime.
- **No bundled compiler is used on Linux.** TCC and the Windows SDL2 binaries
  in `game/third_party/` are ignored by the Linux build. The kit uses the
  same C sources and deterministic generators on both platforms.

Examples:
```
# Debian/Ubuntu
sudo apt install build-essential pkg-config libsdl2-dev python3 python3-venv python3-pip

# Fedora
sudo dnf install gcc pkgconf-pkg-config SDL2-devel python3 python3-pip

# Then install Node.js 20+ by your preferred method and:
python3 -m pip install -r requirements.txt
```
On Fedora, `sdl2-config` (also supplied by `SDL2-devel`) is accepted if
`pkg-config` is not present. If `SDL2-devel` is not found under that name,
locate the provider with `dnf provides 'pkgconfig(sdl2)'`. On Fedora
Silverblue/Kinoite, run the build inside a Toolbox/distrobox container or
layer the packages with `rpm-ostree`.

Run `doctor.cmd` (Windows) or `./doctor.sh` (Linux) any time to check all of
the above plus your inputs and the package manifest before a full setup.

## What is NOT included

- No SotN game files (disc, overlays, sprites, audio) — extracted from **your**
  disc at setup time into `work/`, never redistributed.
- No SMW ROM — your ROM is copied (normalized) into the build locally.
- No prebuilt `smw.exe` / `smw` / `smw_assets.dat` / audio / art — all
  generated and hash-verified locally during setup.
- `inputs/`, `work/`, `run/`, and `logs/` are yours and local. Do not share
  them; they contain your media-derived data.

## Controls

Default keyboard map is in `run/smw.ini` (`[GamepadMap]`/`[KeyMap]`, editable):

| SNES pad | Keyboard (default) |
|---|---|
| Up / Down / Left / Right | ↑ ↓ ← → |
| Select / Start | Right Shift / Enter |
| A / B / X / Y | X / Z / S / A |
| L / R | C / V |

Handy keys: `Alt+Enter` fullscreen, `Shift+P` pause, `Tab` turbo,
`Ctrl+R` reset, `F1`–`F10` load state, `Shift+F1`–`Shift+F10` save state,
`Ctrl+Up`/`Ctrl+Down` window size. Gamepad mapping is also in `smw.ini`.

## Render policy flags

The launcher sets `RICHTER_POLICY` for the game process:

- default: `vram=1,pal=1` (full port rendering path)
- `play.cmd --safe` / `./play.sh --safe`: `vram=0,pal=0` (compatibility path
  if you see graphical glitches)
- override: `play.cmd --policy <value>` / `./play.sh --policy <value>`

Trace capture: `play.cmd --trace` / `./play.sh --trace` writes
`richter_trace.csv` under `logs/play-<timestamp>/`.

## Launcher companions

`launch.json` can declare helper programs (overlays, capture tools, etc.)
that the launcher starts/stops around the game. Default is empty
(`"companions": []`); see `launch.example.json` and `docs/LAUNCHER.md` for
the schema (phases `pre`/`with`/`post`, argv arrays, placeholders).

## Known issues / v1.1.4 status

- Playable v1.1.4 (game build batch 34); not a bug-free full-parity claim.
  Known inherited limits: Grab Block layer-2 / screen-edge / boss-room /
  no-free-sprite-slot cases are not player-retested; several recent batch
  fixes are still awaiting confirmation; HUD re-extraction is not included.
- v1.1.4 fixes (player-confirmed): crouch underwater on a surface only
  (while standing on a floor/platform in water: hold Down → crouch pose;
  Down + attack → crouch-whip; Down + Up + attack → crouch subweapon; Down
  stays stripped while swimming freely); item-crash i-frames (all crash
  states refresh 16 frames per tick; pinwheel
  crash flashes refresh 10 while flashing; hits during a crash/flash are
  ignored — no hurt, no subweapon drop, no death — then the remaining frames
  count down). Native High Jump's 4-frame refresh is not included.
- Damage-rule fix (v1.1.1, unchanged since): player-confirmed; with a
  subweapon equipped a hit drops it and Richter lives; with no subweapon
  equipped a hit kills, in normal, water, and boss rooms alike.
- PNG assets are accepted as pixel-identical when only the DEFLATE stream
  differs (zlib vs zlib-ng); WAVs, binaries and the 16 generated C/H files
  remain byte-pinned.
- Windows `smw.exe` is the pinned batch-34 build (SHA-256 checked by
  `--strict`: `592aae9c…0aedb1`). Linux `smw` is built with your distro
  compiler and SDL2, so its ELF hash varies by toolchain and is recorded (not
  pinned) in `run/kit-build.json`.
- Linux support is new in v1.1.x. On a real Fedora desktop, v1.1.3
  completed SotN extraction (including the zlib-ng PNG pixel verification),
  generation, the native build and promotion of `run/`; v1.1.4 keeps that
  extraction/verification code unchanged. The Linux build was also
  compile/link verified against SDL2 2.0.14 and 2.26.5. A complete
  playthrough on a real Linux desktop is still pending. Please report what
  you hit through whichever channel you received the kit from.
- No macOS or non-x86_64 support in this version.

## Legal / licensing

This kit is **AGPL-3.0-or-later** (see `LICENSE`). The SMW engine portion is
snesrev's SMW decompilation/recompilation (MIT + Opus license bundled); the
Richter behavior port derives from the AGPL-3.0-or-later sotn-decomp project
(see `LICENSES/session18-ATTRIBUTION.md`). Bundled Windows toolchain
components (TCC, SDL2, gl_core, stb) keep their own licenses — see
`LICENSES/NOTICE.md`.

No Nintendo or Konami data is included, and this project is not affiliated
with or endorsed by Nintendo or Konami. You must own legitimate copies of
both games. This is not legal advice; see `docs/LEGAL_BOUNDARY.md`.

## Documentation

- `START-HERE.txt` — one-screen quickstart
- `docs/PROVENANCE.md` — where every generated file comes from, pinned hashes
- `docs/LAUNCHER.md` — launcher CLI, `launch.json`, environment contract
- `docs/TROUBLESHOOTING.md` — common failures and fixes (Windows and Linux)
- `docs/LEGAL_BOUNDARY.md` — license boundary in plain language
- `LICENSES/NOTICE.md` — bundled third-party licenses and sources

## Development layout (what setup does)

```
inputs/            your SotN dump (Track 1 .bin, or .cue + .bin set) + SMW .sfc/.smc (never shipped)
work/sotn-pack/    SotN pack extracted by tools/sotn-pack (node)
work/generated/    16 generated C/H files + 30 SFX wavs, hash-verified
work/run-stage/    pristine game/ + generated files, built here first
run/               promoted only on full success (atomic); saves/ini preserved
logs/              per-run setup/play logs
tools/forge.py     doctor / setup / launch / manifest (stdlib only)
tools/gen/         deterministic generators (media -> C/H)
tools/expected/    pinned SHA-256/SHA-1 expectations checked during setup
game/build_port.bat Windows port build (bundled TCC + SDL2)
game/build_port.sh  Linux port build (system CC + system SDL2)
setup.cmd / setup.sh, play.cmd / play.sh, doctor.cmd / doctor.sh, launch.cmd / launch.sh
```
