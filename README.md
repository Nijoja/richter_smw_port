AI (specifically Deepseek v4.1 Flash 1017 & 1214) assisted in this project.

# Richter SMW Port

Source-only, bring-your-own-media **Windows + Linux** kit that builds a playable Richter Belmont in *Super Mario World* port from your own copies of *Castlevania: Symphony of the Night* (USA, Track 1) and *Super Mario World* (USA).

**Nothing proprietary ships here:** no SotN disc data, no SMW ROM, no prebuilt game executable, no extracted art or audio, and no `smw_assets.dat`. Setup extracts and generates everything locally from your own legally owned media and verifies pinned hashes before writing `run/`.

## Download

- **Release:** [Releases](https://github.com/Nijoja/richter_smw_port/releases/latest) — `richter-smw-kit-v1.1.1.zip`
- **Direct ZIP in repo:** [`richter-smw-kit-v1.1.1.zip`](richter-smw-kit-v1.1.1.zip)
- **SHA-256:** `73ce61abaa5e8a899def4c4ffed74d8f009283393e1c3bb1971c2099de422e61` (4,410,704 bytes)
- **Source tree:** [`richter-smw-kit-v1.1.1/`](richter-smw-kit-v1.1.1/) — same contents as the ZIP

## Quick start

1. Unzip the kit somewhere with an ASCII path.
2. Put your own game files in `inputs/`:
   - *Castlevania: Symphony of the Night* (USA) Track 1 `.bin` — raw 2352-byte sectors, single track
   - *Super Mario World* (USA) `.sfc` or `.smc` (copier header stripped automatically)
3. Install prerequisites (see below), then run setup:
   - **Windows:** `setup.cmd`
   - **Linux:** `./setup.sh` (or `sh setup.sh`)
4. Play:
   - **Windows:** `play.cmd`
   - **Linux:** `./play.sh` (or `sh play.sh`)

`doctor.cmd` / `./doctor.sh` checks prerequisites, inputs, hashes, and the package manifest. The full manual is in [`richter-smw-kit-v1.1.1/README.md`](richter-smw-kit-v1.1.1/README.md); platform-specific troubleshooting and launcher docs are under [`richter-smw-kit-v1.1.1/docs/`](richter-smw-kit-v1.1.1/docs/).

## Requirements

- **Common:** Python 3.11+ with Pillow and numpy (`requirements.txt` pins them), Node.js 20+, and your own SotN USA Track 1 `.bin` + SMW USA ROM.
- **Windows 10/11 x64:** no compiler install needed — TCC 0.9.27 and SDL2 2.28.1 are bundled. Some antivirus tools may flag the bundled compiler or the unsigned locally built `smw.exe`; see `docs/TROUBLESHOOTING.md`.
- **Linux x86_64:** a C compiler (`gcc` or `clang`), SDL2 development files ≥ 2.0.14 (2.24+ recommended), and `pkg-config` or `sdl2-config`.
  - Debian/Ubuntu: `sudo apt install build-essential pkg-config libsdl2-dev python3 python3-venv python3-pip`
  - Fedora: `sudo dnf install gcc pkgconf-pkg-config SDL2-devel python3 python3-pip`
  - Arch: `sudo pacman -S base-devel pkgconf sdl2`
  - Then: `python3 -m pip install -r requirements.txt` (use a virtual environment if your distro blocks system pip installs).

## What’s in v1.1.1

- **Windows + Linux support:** Windows builds a pinned batch-33 `smw.exe` with bundled TCC + SDL2; Linux builds `smw` natively against your system compiler and SDL2. Shims: `setup.cmd`/`setup.sh`, `play.cmd`/`play.sh`, `doctor.cmd`/`doctor.sh`, `launch.cmd`/`launch.sh`.
- **Damage-rule fix (all rooms):** a hit with a subweapon equipped drops that subweapon as a recoverable item and Richter survives with hurt i-frames; with no subweapon equipped a hit is lethal — in normal, water, and boss rooms alike.
- **Deterministic pipeline:** setup verifies extracted SotN assets, regenerates all 16 SotN-derived C/H files and 30 SFX locally (byte-pinned), extracts SMW assets from your ROM, builds, and atomically promotes `run/`.
- **Launcher:** render-policy flags (`--safe`, `--policy`), trace capture (`--trace`), smoke test (`--smoke`), optional `launch.json` companions (empty by default), and per-run logging.

### Build pins (v1.1.1)

- Windows `smw.exe`: 2,506,240 bytes, SHA-256 `7BA32D748955091A6CF27C78B2437CBDB954A1C354A387A5AC744022EFB0CCF1` (checked by `setup --strict`)
- `smw_assets.dat`: 880,156 bytes, SHA-256 `86274EB42561664D68710B8912294DD6D3CC84C4E4A7CBE9D26A8CA6256CC6B6`
- Linux `smw`: ELF hash varies with distro compiler/SDL2 and is recorded (not pinned) in `run/kit-build.json`; generated files and assets remain pinned.

### Known limitations / pending

- **Linux desktop runtime is newly added in v1.1.x** and still needs its first full playthrough on a real Linux desktop. Compile/link was verified against SDL2 2.0.14 and 2.26.5.
- Inherited gameplay edge cases remain open/unretested: Grab Block layer-2 / screen-edge / boss-room / no-free-sprite-slot cases, several recent batch retests, and HUD re-extraction (not included).
- No macOS or non-x86_64 build support.

## Legal / licensing

The combined port is distributed under **AGPL-3.0-or-later** (see [`LICENSE`](LICENSE) and `LICENSES/`). The SMW engine portion is snesrev’s SMW decompilation/recompilation (MIT + Opus); the Richter behavior port derives from the AGPL-3.0-or-later sotn-decomp project; bundled third-party components (TCC, SDL2, gl_core, stb) retain their own licenses — see [`richter-smw-kit-v1.1.1/LICENSES/NOTICE.md`](richter-smw-kit-v1.1.1/LICENSES/NOTICE.md).

No Nintendo or Konami game data is included. You must own legitimate copies of both games. Do not share your `inputs/`, `work/`, or `run/` folders — they contain media derived from your own copies. This project is not affiliated with or endorsed by Nintendo or Konami. This is a plain-language summary, not legal advice; see `docs/LEGAL_BOUNDARY.md` inside the kit.
