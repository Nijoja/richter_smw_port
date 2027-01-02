AI (specifically Deepseek v4.1 Flash 1017 & 1214) assisted in this project.

# Richter SMW Port

Source-only, bring-your-own-media **Windows + Linux** kit that builds a playable Richter Belmont in *Super Mario World* port from your own copies of *Castlevania: Symphony of the Night* (USA) and *Super Mario World* (USA, SNES).

**Nothing proprietary ships here:** no SotN disc data, no SMW ROM, no prebuilt game executable, no extracted art or audio, and no `smw_assets.dat`. Setup extracts and generates everything locally from your own legally owned media and verifies pinned hashes before writing `run/`.

## Download

- **Release:** [Releases](https://github.com/Nijoja/richter_smw_port/releases/latest) — `richter-smw-kit-v1.1.4.zip`
- **Direct ZIP in repo:** [`richter-smw-kit-v1.1.4.zip`](richter-smw-kit-v1.1.4.zip)
- **SHA-256:** `8d452b8834e76e17831a275fcaeb2c5297f142c1fd5d6f40331e8c80bb4795fe` (4,437,618 bytes)
- **Source tree:** [`richter-smw-kit-v1.1.4/`](richter-smw-kit-v1.1.4/) — same contents as the ZIP

## Quick start

1. Unzip the kit somewhere with an ASCII path.
2. Put your own game files in `inputs/`:
   - *Castlevania: Symphony of the Night* (USA) disc dump — either the raw Track 1 `.bin` alone, or the whole dump: the `.cue` plus its Track 1 data `.bin` and any Track 2 audio `.bin`. Setup auto-selects the ISO 9660 data track and ignores audio tracks. `--disc` also accepts the dump's `.cue`.
   - *Super Mario World* (USA) **SNES** ROM — `.sfc` or `.smc` (copier header stripped automatically). This is a Super Nintendo file, **not** a PlayStation `.cue`/`.bin` disc image; if it is in a `.zip`/`.7z`, extract it first.
   - A PlayStation BIOS (`SCPH1001.BIN` etc.) is **not needed** by this kit; it is ignored if present.
3. Install prerequisites (see below), then run setup:
   - **Windows:** `setup.cmd`
   - **Linux:** `./setup.sh` (or `sh setup.sh`)
4. Play:
   - **Windows:** `play.cmd`
   - **Linux:** `./play.sh` (or `sh play.sh`)

`doctor.cmd` / `./doctor.sh` checks prerequisites, inputs, hashes, and the package manifest. The full manual is in [`richter-smw-kit-v1.1.4/README.md`](richter-smw-kit-v1.1.4/README.md); platform-specific troubleshooting and launcher docs are under [`richter-smw-kit-v1.1.4/docs/`](richter-smw-kit-v1.1.4/docs/).

## Requirements

- **Common:** Python 3.11+ with Pillow and numpy (`requirements.txt` pins them), Node.js 20+, and your own SotN USA disc dump + SMW USA SNES ROM.
- **Windows 10/11 x64:** no compiler install needed — TCC 0.9.27 and SDL2 2.28.1 are bundled. Some antivirus tools may flag the bundled compiler or the unsigned locally built `smw.exe`; see `docs/TROUBLESHOOTING.md`.
- **Linux x86_64:** a C compiler (`gcc` or `clang`), SDL2 development files ≥ 2.0.14 (2.24+ recommended), and `pkg-config` or `sdl2-config`.
  - Debian/Ubuntu: `sudo apt install build-essential pkg-config libsdl2-dev python3 python3-venv python3-pip`
  - Fedora: `sudo dnf install gcc pkgconf-pkg-config SDL2-devel python3 python3-pip`
  - Arch: `sudo pacman -S base-devel pkgconf sdl2`
  - Then: `python3 -m pip install -r requirements.txt` (use a virtual environment if your distro blocks system pip installs).

## What’s in v1.1.4

v1.1.4 is a gameplay-fix release on top of v1.1.3 — the first game-code changes since v1.1.1. **Windows `smw.exe` is now the pinned batch-34 build.** Extraction, generation, generated-file pins, asset pins and launchers are unchanged from v1.1.3. Both fixes were player-confirmed.

- **Crouch underwater (on a surface only):** holding Down while standing on a surface in water (e.g. the floor of a water room) now enters the crouch stance, and crouch-whip (Down + attack) and crouch subweapon (Down + Up + attack) work there. While swimming freely in open water Down stays stripped (no mid-water crouch). Vanilla swim motion/collision still owns movement; slide/blade dash/high jump/crash still stay off in true water.
- **Item-crash invincibility frames:** item crashes now grant the native SotN invincibility window. Every crash state (Flame Whip, Dagger, Axe, Grand Cross, Cross, Bible, Stopwatch, Rebound, Vibhuti, Agunea, Hydro Storm) refreshes 16 frames per tick, and the pinwheel crash flashes (Hydro Storm, Bible, Stopwatch, Rebound, Vibhuti, Agunea) refresh 10 frames per tick for as long as Richter is flashing. Enemy contact during a crash/flash is ignored — no hurt animation, no subweapon drop, no death. After the crash/flash ends the remaining frames count down (at most 15 ticks), then the normal damage rule applies again. The row-2 flashes (Dagger/Axe/Grand Cross) have no extra blink refresh, as in SotN. (Native High Jump's 4-frame refresh is not included.)
- **Carried from v1.1.3:** Linux PNG asset verification by decoded RGBA8 pixels (`data/png_rgba.json`) when PNG DEFLATE bytes differ (zlib-ng on Fedora 40+ and others); WAVs, binaries and the 16 generated C/H files remain byte-pinned. Fedora extraction, generation and native build are confirmed; a complete Linux playthrough is still pending.
- **Carried from v1.1.2:** multi-track SotN dumps (`.cue` + Track 1 data `.bin` + Track 2 audio `.bin`) work out of the box; audio tracks and PlayStation BIOS files (`SCPH1001.BIN` etc.) are ignored; `--disc dump.cue` is accepted; wrong-ROM diagnostics list and label what is in `inputs/`; extensions are case-insensitive; auto-detection picks the pinned US ROM when several ROMs exist; Windows `setup.cmd`/`play.cmd`/`doctor.cmd`/`launch.cmd` return the real exit code.
- **Inherited from v1.1.1:** Windows + Linux support, the all-rooms damage-rule fix (hit with a subweapon equipped → drop it and survive; hit with no subweapon → lethal), deterministic pipeline, and launcher.

### Build pins (v1.1.4)

- Windows `smw.exe`: 2,506,752 bytes, SHA-256 `592AAE9C38199878513861467FF5C577707C7B64243FF3F48598BFC8790AEDB1` (batch 34, checked by `setup --strict`)
- `smw_assets.dat`: 880,156 bytes, SHA-256 `86274EB42561664D68710B8912294DD6D3CC84C4E4A7CBE9D26A8CA6256CC6B6`
- Linux `smw`: ELF hash varies with distro compiler/SDL2 and is recorded (not pinned) in `run/kit-build.json`; generated files and assets remain pinned.

### Known limitations / pending

- **Linux desktop runtime is newly added in v1.1.x.** With v1.1.3, SotN extraction (including the zlib-ng PNG pixel verification), generation, native build and `run/` promotion completed on a real Fedora desktop; v1.1.4 keeps that extraction/verification code unchanged. Compile/link was also verified against SDL2 2.0.14 and 2.26.5. A full playthrough on a real Linux desktop is still pending.
- v1.1.4 by design: crouch underwater only while standing on a surface (never while freely swimming); native High Jump's 4-frame refresh is not included.
- Inherited gameplay edge cases remain open/unretested: Grab Block layer-2 / screen-edge / boss-room / no-free-sprite-slot cases, several recent batch retests, and HUD re-extraction (not included).
- No macOS or non-x86_64 build support.

## Legal / licensing

The combined port is distributed under **AGPL-3.0-or-later** (see [`LICENSE`](LICENSE) and `LICENSES/`). The SMW engine portion is snesrev’s SMW decompilation/recompilation (MIT + Opus); the Richter behavior port derives from the AGPL-3.0-or-later sotn-decomp project; bundled third-party components (TCC, SDL2, gl_core, stb) retain their own licenses — see [`richter-smw-kit-v1.1.4/LICENSES/NOTICE.md`](richter-smw-kit-v1.1.4/LICENSES/NOTICE.md).

No Nintendo or Konami game data is included. You must own legitimate copies of both games. Do not share your `inputs/`, `work/`, or `run/` folders — they contain media derived from your own copies. This project is not affiliated with or endorsed by Nintendo or Konami. This is a plain-language summary, not legal advice; see `docs/LEGAL_BOUNDARY.md` inside the kit.
