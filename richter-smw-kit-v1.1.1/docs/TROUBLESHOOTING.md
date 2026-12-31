# Troubleshooting

Start with `doctor.cmd` (Windows) or `./doctor.sh` (Linux) — it prints
OS/arch, Python + Pillow/numpy versions, Node version, compiler/SDL2
availability (Linux), bundled-toolchain presence (Windows), input hashes,
manifest status, and `run/` status, and names the first thing to fix.
Setup/play logs live in `logs/setup-<timestamp>/` and `logs/play-<timestamp>/`;
extraction in `work/logs/extract.log`.

## Python / Pillow / numpy missing

- Setup/play shims say "Python 3.11+ not found":
  - **Windows:** install Python 3.11+ from python.org with **"Add python.exe
    to PATH"** checked, then reopen the terminal. The shims try `py -3`
    first, then `python`.
  - **Linux:** install your distro's Python 3.11+ (`python3`); the shims try
    `python3` then `python`.
- `Pillow missing` / `numpy missing`:
  - Windows: `py -m pip install -r requirements.txt`
  - Linux: `python3 -m pip install -r requirements.txt`
  Pins Pillow 12.1.1 and numpy 2.4.2.
- Linux "externally-managed-environment" (PEP 668): use a virtual
  environment:
  ```
  python3 -m venv .venv
  . .venv/bin/activate
  python -m pip install -r requirements.txt
  ./setup.sh
  ```
  Run `./setup.sh` and `./play.sh` from that same activated shell.
- `pip` missing: `python3 -m ensurepip --upgrade` (or install
  `python3-pip` / `python3-venv`).
- Wrong interpreter picked up (e.g. Microsoft Store stub `python.exe` on
  Windows): install from python.org, or pass the real interpreter explicitly
  (`py -3.11 tools\forge.py setup`).

## Node missing or too old

Setup needs Node 20+ on PATH (24 tested); no `npm install` is required — if
anything tells you to run npm, something is wrong.

- Windows: install from nodejs.org and reopen the terminal.
- Linux: your distro's `nodejs` package may be older than 20 (for example
  Ubuntu 24.04 ships 18). Install a current Node via NodeSource packages or
  nvm, reopen the terminal, and run `./doctor.sh` again.

## Linux build prerequisites

The Linux build uses your system compiler and SDL2 development package; it
does not use the bundled Windows TCC/SDL2.

- `C compiler not found`: install a compiler.
  - Debian/Ubuntu: `sudo apt install build-essential`
  - Fedora: `sudo dnf install gcc`
  - Arch: `sudo pacman -S base-devel`
  You can also select a compiler explicitly: `CC=clang ./setup.sh`.
- `SDL2 development files not found` / `pkg-config` failure: install the
  development package and pkg-config.
  - Debian/Ubuntu: `sudo apt install pkg-config libsdl2-dev`
  - Fedora: `sudo dnf install pkgconf-pkg-config SDL2-devel`
  - Arch: `sudo pacman -S pkgconf sdl2`
  The build script uses `pkg-config sdl2`, falling back to `sdl2-config`.
- `SDL2 ... is too old`: SDL2 2.0.14 or newer is required (2.24+ recommended).
  Newer distros are fine; old LTS releases may need a newer SDL2 from your
  distro's backports or a manual install.
- `Permission denied` running `./setup.sh` or `./play.sh`: the execute bit
  was lost (common when copying through Windows/FAT/network shares). Run
  `chmod +x setup.sh play.sh doctor.sh launch.sh game/build_port.sh`, or
  invoke them with `sh setup.sh` / `sh play.sh`.
- Native compile error in `build_port.sh`: the full compiler output is in
  `logs/setup-<timestamp>/build.log`. Make sure the compile error mentions
  your compiler/SDL2 versions; try `CC=clang ./setup.sh` to compare GCC vs
  Clang. Do not use `-Werror` in `CFLAGS`; the decompiled code emits warnings
  by design.
- Game exits with `error while loading shared libraries: libSDL2-2.0.so.0`:
  the runtime SDL2 library is missing. On Debian/Ubuntu install
  `libsdl2-2.0-0` (normally pulled in by `libsdl2-dev`). The Linux binary
  links dynamically to system SDL2 and is not portable to machines without
  it.
- No window / "Could not initialize SDL video": run from a local graphical
  session (X11 or Wayland). The launcher keeps `DISPLAY`, `WAYLAND_DISPLAY`,
  `XDG_RUNTIME_DIR`, `XAUTHORITY`, and the session bus variables for SDL.
  Plain SSH sessions without X11 forwarding have no display.
- Audio device failure: SDL uses your desktop audio stack (PulseAudio or
  PipeWire/Pulse compatibility). Make sure the session is running and has an
  audio output device available.

## Wrong ROM

- Setup requires the **USA** SMW ROM. After stripping an optional 512-byte
  copier header the image must be exactly 524,288 bytes with SHA-1
  `6b47bb75d16514b6a476aa0c73a683a2a4c18765`. A hacked/translated/EU ROM or a
  `.smc` with extra junk fails this check on purpose (`restool` would reject
  it too). `--allow-any-rom` downgrades this to a warning for experiments.
- Multiple ROMs in `inputs/`: only one `.sfc`/`.smc` is auto-detected; pass
  `--rom PATH` explicitly.

## Wrong disc / cooked images

- Use the **USA Track 1** `.bin` (raw, 2352-byte sectors, single track).
  Pinned SHA-256: `ce01203a…d8d7c` (538,655,040 bytes). A mismatch is a
  warning, not an automatic failure — different dumps of the same track can
  differ — but extraction failures afterwards usually mean a cooked (2048)
  image, a multi-track/.cue-merged image, or the wrong region/track.
  Re-dump as raw single-track Track 1.
- Multiple `.bin` files in `inputs/`: pass `--disc PATH` explicitly.

## Antivirus quarantined tcc.exe / smw.exe (Windows)

The Windows kit bundles the TCC compiler and builds an unsigned executable,
which some AV products flag. If `tcc.exe` or `smw.exe` vanished after
unzip/build: allowlist the kit folder in your AV, restore the quarantined
files from the AV vault, and re-run setup. Setup refuses to run `run/smw.exe`
while an instance from this kit is already running (checked by full image
path) — close the game window first. Linux never executes the bundled Windows
binaries, so this does not apply there.

## Path problems

- Non-ASCII characters in the kit path (accents, CJK) can break TCC/Node on
  Windows. `doctor` warns; moving the kit to e.g. `C:\smw-kit\` fixes it.
  ASCII paths such as `/home/you/smw-kit/` are recommended on Linux too.
- Very long paths: keep the kit near the drive/filesystem root.
- Network/USB drives with slow file locks can stall the atomic promote;
  a local disk path is recommended.
- Linux filenames are case-sensitive. Keep the kit folder intact as unzipped;
  do not rename `inputs`, `game`, `tools`, or `run`.

## Stale build / half-finished setup

Setup builds into `work/run-stage/` and only promotes to `run/` on full
success, so a failed run leaves your existing `run/` untouched. To force a
clean slate: `setup.cmd --clean` (Windows) or `./setup.sh --clean` (Linux),
which deletes `work/`. `--reuse-extract` skips re-extracting the SotN pack if
`work/sotn-pack/` already validates. Previous `run/` copies are kept under
`work/backups/run-<timestamp>/` — copy `saves/`/`smw.ini` back from there if
you ever need them.

Exit codes: `2` preflight/inputs, `3` extraction, `4` generation/build/promote
(see the log dir printed on failure).
