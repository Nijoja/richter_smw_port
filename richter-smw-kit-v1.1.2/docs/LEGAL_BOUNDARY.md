# Legal boundary (plain-language summary, not legal advice)

## What this kit is

The Richter SMW kit v1.1.2 source is distributed under the
**GNU Affero General Public License v3.0 or later (AGPL-3.0-or-later)** —
see `LICENSE`. The combined port (SMW engine + Richter behavior port) is a
derivative work, so the combined source is under AGPL-3.0-or-later. If you
redistribute the source or a modified version, the AGPL terms (including
providing corresponding source) apply to the combined work.

## Component licenses

- **snesrev SMW engine** (`game/src` base, `game/assets`, `game/smb1`,
  `game/smbll`): MIT license, plus the Opus codec license for its audio
  decoder — see `LICENSES/snesrev-MIT-Opus.txt`.
- **Richter behavior port** (derived from the sotn-decomp project, itself
  AGPL-3.0-or-later; plus this lab's original work): see
  `LICENSES/session18-ATTRIBUTION.md` for the full provenance record.
- **Bundled Windows toolchain** (TCC 0.9.27, SDL2 2.28.1, gl_core, stb_image):
  each under its own license — see `LICENSES/NOTICE.md` and
  `LICENSES/TCC-win32.txt`, `LICENSES/SDL2-zlib.txt`. On Linux the kit uses
  your distro's compiler and SDL2 runtime instead of the bundled Windows
  binaries; those remain under their own licenses.

## What is deliberately NOT here

- **No game data.** No Nintendo or Konami assets, ROMs, disc images,
  executables, extracted audio, or art ship in this kit. Setup generates
  everything from **your own** copies on **your** machine.
- You must own legitimate copies of both games to use the kit. Extracting
  assets from your own disc/ROM for personal use is your responsibility
  under your local law.
- **Do not redistribute** `inputs/`, `work/`, or `run/` — they contain
  media derived from your copies. Share the kit source (under AGPL) and the
  pinned hashes instead; others repeat the setup with their own media.
- This project is **not affiliated with or endorsed by Nintendo or Konami**.
  "Super Mario World" and "Castlevania: Symphony of the Night" are
  trademarks of their respective owners; game data remains theirs.

This page summarizes the boundary for users; it is not legal advice. When in
doubt, read the license texts under `LICENSES/` and `LICENSE`.
