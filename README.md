AI (specifically Deepseek v4.1 Flash 1017 & 1214) assisted in this project.

# Richter SMW Port

Source-only, bring-your-own-media **Windows + Linux** kit that builds a playable Richter Belmont in *Super Mario World* port from your own copies of *Castlevania: Symphony of the Night* (USA) and *Super Mario World* (USA, SNES).

**Nothing proprietary ships here:** no SotN disc data, no SMW ROM, no prebuilt game executable, no extracted art or audio, and no `smw_assets.dat`. Setup extracts and generates everything locally from your own legally owned media and verifies pinned hashes before writing `run/`.

## Download

- **Release:** [Releases](https://github.com/Nijoja/richter_smw_port/releases/latest) — `richter-smw-kit-v1.1.3.zip`
- **Direct ZIP in repo:** [`richter-smw-kit-v1.1.3.zip`](richter-smw-kit-v1.1.3.zip)
- **SHA-256:** `b7e034bb651c29506c49405f960d1e4e582dc80f56e61844d1dca4791549e9bf` (4,434,595 bytes)
- **Source tree:** [`richter-smw-kit-v1.1.3/`](richter-smw-kit-v1.1.3/) — same contents as the ZIP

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

`doctor.cmd` / `./doctor.sh` checks prerequisites, inputs, hashes, and the package manifest. The full manual is in [`richter-smw-kit-v1.1.3/README.md`](richter-smw-kit-v1.1.3/README.md); platform-specific troubleshooting and launcher docs are under [`richter-smw-kit-v1.1.3/docs/`](richter-smw-kit-v1.1.3/docs/).

## Requirements

- **Common:** Python 3.11+ with Pillow and numpy (`requirements.txt` pins them), Node.js 20+, and your own SotN USA disc dump + SMW USA SNES ROM.
- **Windows 10/11 x64:** no compiler install needed — TCC 0.9.27 and SDL2 2.28.1 are bundled. Some antivirus tools may flag the bundled compiler or the unsigned locally built `smw.exe`; see `docs/TROUBLESHOOTING.md`.
- **Linux x86_64:** a C compiler (`gcc` or `clang`), SDL2 development files ≥ 2.0.14 (2.24+ recommended), and `pkg-config` or `sdl2-config`.
  - Debian/Ubuntu: `sudo apt install build-essential pkg-config libsdl2-dev python3 python3-venv python3-pip`
  - Fedora: `sudo dnf install gcc pkgconf-pkg-config SDL2-devel python3 python3-pip`
  - Arch: `sudo pacman -S base-devel pkgconf sdl2`
  - Then: `python3 -m pip install -r requirements.txt` (use a virtual environment if your distro blocks system pip installs).

## What’s in v1.1.3

v1.1.3 is a Linux extraction fix on top of v1.1.2. **No game-code changes; Windows `smw.exe` remains the pinned batch-33 build from v1.1.1.**

- **Linux PNG asset check fixed (zlib-ng):** on distros whose system zlib is zlib-ng (Fedora 40+ and others), regenerating the 241 pose/arm/whip PNGs produces valid PNGs with the same pixels but different DEFLATE bytes. v1.1.1/v1.1.2 compared PNG files byte-for-byte and aborted with `FAIL size mismatch` / `FAIL sha256 mismatch` on `assets/poses/pose_*.png`. v1.1.3's `verify-assets.cjs` still accepts byte-identical PNGs, and when PNG bytes differ it decodes the PNG and compares the 8-bit RGBA pixels against the new hash-only `data/png_rgba.json` manifest. Any pixel difference, missing digest, or corrupt PNG still fails. WAVs, binaries, and the 16 generated C/H files remain byte-pinned.
- **Carried from v1.1.2:** multi-track SotN dumps (`.cue` + Track 1 data `.bin` + Track 2 audio `.bin`) work out of the box; audio tracks and PlayStation BIOS files (`SCPH1001.BIN` etc.) are ignored; `--disc dump.cue` is accepted; wrong-ROM diagnostics list and label what is in `inputs/`; extensions are case-insensitive; auto-detection picks the pinned US ROM when several ROMs exist; Windows `setup.cmd`/`play.cmd`/`doctor.cmd`/`launch.cmd` return the real exit code.
- **Inherited from v1.1.1:** Windows + Linux support, the all-rooms damage-rule fix (hit with a subweapon equipped → drop it and survive; hit with no subweapon → lethal), deterministic pipeline, and launcher.

### Build pins (v1.1.3)

- Windows `smw.exe`: 2,506,240 bytes, SHA-256 `7BA32D748955091A6CF27C78B2437CBDB954A1C354A387A5AC744022EFB0CCF1` (batch 33, checked by `setup --strict`)
- `smw_assets.dat`: 880,156 bytes, SHA-256 `86274EB42561664D68710B8912294DD6D3CC84C4E4A7CBE9D26A8CA6256CC6B6`
- Linux `smw`: ELF hash varies with distro compiler/SDL2 and is recorded (not pinned) in `run/kit-build.json`; generated files and assets remain pinned.

### Known limitations / pending

- **Linux desktop runtime is newly added in v1.1.x** and still needs its first full playthrough on a real Linux desktop. Compile/link was verified against SDL2 2.0.14 and 2.26.5; v1.1.3's zlib-ng PNG byte difference was reproduced and passed in full Windows pipeline runs (both 241-file and all-363-PNG cases). The real Linux extraction/build/play run is still pending.
- Inherited gameplay edge cases remain open/unretested: Grab Block layer-2 / screen-edge / boss-room / no-free-sprite-slot cases, several recent batch retests, and HUD re-extraction (not included).
- No macOS or non-x86_64 build support.

## Legal / licensing

The combined port is distributed under **AGPL-3.0-or-later** (see [`LICENSE`](LICENSE) and `LICENSES/`). The SMW engine portion is snesrev’s SMW decompilation/recompilation (MIT + Opus); the Richter behavior port derives from the AGPL-3.0-or-later sotn-decomp project; bundled third-party components (TCC, SDL2, gl_core, stb) retain their own licenses — see [`richter-smw-kit-v1.1.3/LICENSES/NOTICE.md`](richter-smw-kit-v1.1.3/LICENSES/NOTICE.md).

No Nintendo or Konami game data is included. You must own legitimate copies of both games. Do not share your `inputs/`, `work/`, or `run/` folders — they contain media derived from your own copies. This project is not affiliated with or endorsed by Nintendo or Konami. This is a plain-language summary, not legal advice; see `docs/LEGAL_BOUNDARY.md` inside the kit.
