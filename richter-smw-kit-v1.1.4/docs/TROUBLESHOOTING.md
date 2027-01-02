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

## Linux: `FAIL size mismatch` / `FAIL sha256 mismatch` on `assets/poses/*.png` (fixed in v1.1.3)

- **Symptom (v1.1.2 and earlier on Linux, e.g. Fedora 40+):** extraction
  aborts with hundreds of lines like
  ```
  FAIL size mismatch: assets/poses/pose_002_bodyonly.png (recorded 976, actual 974)
  FAIL sha256 mismatch: assets/poses/pose_001_bodyonly.png (recorded ..., actual ...)
  FAIL assets 241/482 verified, 241 problem(s)
  ```
  (only the 241 pose/arm/whip PNGs; WAVs and the other PNGs pass).
- **Cause:** the PNG deflate stream depends on the zlib implementation.
  Fedora 40+ (and other distros that switched) use **zlib-ng** as the system
  zlib; Python's `zlib` module (used to write those PNGs) then produces a
  different but equally valid IDAT stream. Decoded pixels are identical, so
  the game and generated C/H files are unaffected — only the recorded PNG
  byte sizes/sha256 differ. v1.1.1/v1.1.2 checked PNGs byte-for-byte and
  rejected them.
- **Fix:** use **v1.1.3 or newer**. Its `verify-assets.cjs` still accepts
  byte-identical PNGs (all assets on Windows/Debian/Ubuntu), and when PNG
  bytes differ it decodes the PNG (pure Node `zlib.inflateSync`) and compares
  the 8-bit RGBA pixels against `work/sotn-pack/data/png_rgba.json`
  (generated from the frozen pack; hash-only). Any pixel difference, missing
  digest, or corrupt PNG still fails. The `PASS assets ...` line reports how
  many PNGs were pixel-identical instead of byte-identical.
- `v1.1.2` had no fix for this; upgrading to v1.1.3 is required on such
  distros. v1.1.3 extraction and build are confirmed working on a real
  Fedora desktop, and v1.1.4 keeps this extraction/verification code
  unchanged. If you still see a PNG failure with v1.1.3 or newer, attach
  `work/logs/extract.log` and your distro/zlib version (`python3 -c
  "import zlib; print(zlib.ZLIB_VERSION, zlib.ZLIB_RUNTIME_VERSION)"`).

## Wrong ROM / "my ROM is a .cue" / PlayStation BIOS

- The SMW ROM is a **Super Nintendo** file: `.sfc` or `.smc`. After
  stripping an optional 512-byte copier header the image must be exactly
  524,288 bytes with SHA-1 `6b47bb75d16514b6a476aa0c73a683a2a4c18765`. A
  hacked/translated/EU ROM or a `.smc` with extra junk fails this check on
  purpose (`restool` would reject it too). `--allow-any-rom` downgrades
  size/hash mismatches to a warning for experiments.
- A `.cue` or `.bin` is **not** a Super Mario World ROM. `.cue`/`.bin`
  files belong to the PlayStation SotN disc side (`inputs/` or `--disc`).
  `SCPH1001.BIN` (512 KiB) is a PlayStation BIOS and is **not needed by
  this kit at all**. If setup says `no .sfc/.smc ROM found in inputs/`, it
  now lists what it found in `inputs/` and labels those files. Typical
  fixes:
  - You downloaded the PlayStation SotN disc (e.g. a PS1 vault page) when
    you also needed the SNES game: use your own Super Mario World (USA)
    SNES ROM dump (`.sfc`/`.smc`), not another `.cue`/`.bin`.
  - The ROM is still inside a `.zip`/`.7z`/`.rar` archive: extract it and
    put the `.sfc`/`.smc` in `inputs/` (or pass `--rom PATH`). Setup does
    not unpack archives.
  - The ROM has an uppercase extension (`.SFC`/`.SMC`): supported since
    v1.1.2.
- Passing a `.cue`/`.bin` disc image or a PlayStation BIOS to `--rom` is
  rejected immediately with a message naming the file-role mix-up.
- Multiple `.sfc`/`.smc` files in `inputs/`: since v1.1.2 setup selects the
  one matching the pinned US ROM and notes what it ignored; if none matches
  it asks for `--rom PATH`.

## Wrong disc / multi-track dumps (.cue + Track 1/Track 2 .bin)

- The kit needs the SotN **USA** disc's ISO 9660 data track. Two common
  layouts work:
  - **Single Track 1 `.bin`** — raw 2352-byte sectors (538,655,040 bytes,
    pinned SHA-256 `ce01203a…d8d7c`), or a cooked 2048-byte/sector `.iso`.
    Raw Track 1 is what the pinned hash describes; cooked images are
    supported by the extractor but carry a warning.
  - **A full multi-track dump** — the `.cue` plus Track 1 data `.bin` and
    Track 2 audio `.bin` (the common two-`.bin` dump layout). Since v1.1.2,
    setup finds the data track by checking for the ISO 9660 `CD001` volume
    descriptor at sector 16, ignores the audio track(s), and prints what
    it selected and ignored. `--disc` also accepts the dump's `.cue` and
    resolves its Track 01 image.
- **PlayStation BIOS files (`SCPH1001.BIN` etc., 512 KiB) are not needed.**
  They are ignored with a note if present in `inputs/`, and passing one as
  `--disc` or `--rom` is an error explaining that no BIOS is used. You can
  delete the BIOS from `inputs/`.
- A single `.bin` that contains Track 1 with audio appended is also
  recognized by its `CD001` signature; the SHA-256 pin warning is expected
  because the file is larger than Track 1 alone. If extraction fails on
  such a merged image, use separate Track 1 `.bin` or the `.cue` set.
- A mismatched SHA-256 is a warning, not an automatic failure — different
  dumps of the same track can differ — but extraction failures afterwards
  usually mean a cooked image, a merged image the extractor cannot read, or
  the wrong region/track. Re-dump as raw Track 1.
- If several ISO 9660 data images are present in `inputs/`, setup asks for
  `--disc PATH` (the Track 1 `.bin` or the `.cue` of the dump you want).
- A `.cue` in `inputs/` is only a descriptor for the SotN disc; it is never
  treated as the SMW ROM.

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
