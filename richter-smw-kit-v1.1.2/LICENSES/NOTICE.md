# NOTICE — bundled third-party components

This kit (Richter SMW Kit v1.1.2) is distributed under AGPL-3.0-or-later
(see `../LICENSE`), except for the third-party components below, which keep
their own licenses. This file lists what is bundled and where to read its
license; it is an index, not legal advice.

| Component | Version / location | License | Source |
|---|---|---|---|
| TinyCC (TCC) | 0.9.27, `game/third_party/tcc/` (`tcc.exe`, `include/`, `lib/`) — Windows build only | LGPL-2.1-or-later (see `TCC-win32.txt`; upstream licensing per `tcc-win32.txt` in the bundle) | https://bellard.org/tcc/ |
| SDL2 | 2.28.1, `game/third_party/SDL2-2.28.1/` (headers + `lib/x64/SDL2.dll`, `.lib`s) — Windows build only; Linux uses the system SDL2 package | zlib-style license — see `SDL2-zlib.txt` | https://github.com/libsdl-org/SDL/releases/tag/release-2.28.1 |
| gl_core | `game/third_party/gl_core/` (`gl_core_3_1.c/.h`) | Public-domain style loader (see header in the files) | Generated OpenGL 3.1 core loader |
| stb_image | `game/third_party/stb/stb_image.h` | MIT / public-domain dual license (see header in the file) | https://github.com/nothings/stb |
| snesrev SMW engine | `game/src` (base), `game/assets`, `game/smb1`, `game/smbll` | MIT + Opus license — see `snesrev-MIT-Opus.txt` | https://github.com/snesrev/smw |
| sotn-decomp (behavioral reference) | Richter port logic in `game/src/rich_*`, `tools/sotn-pack`, `tools/ref` | AGPL-3.0-or-later — see `session18-ATTRIBUTION.md` and `../LICENSE` | https://github.com/Xeeynamo/sotn-decomp |
| AGPL-3.0-or-later full text | — | `AGPL-3.0-or-later.txt` | https://www.gnu.org/licenses/agpl-3.0.html |

Notes:

- TCC and the Windows SDL2 binaries are bundled for convenience; their
  licenses permit redistribution under the terms in the files above.
  Corresponding sources are available at the URLs above.
- On Linux the kit compiles with the system C compiler and links against the
  system SDL2 shared library; no bundled Windows toolchain binary is used or
  redistributed by the kit on Linux.
- No game data from Nintendo or Konami is bundled. Media-derived output
  (`work/`, `run/`) is generated locally from the user's own copies and must
  not be redistributed — see `../docs/LEGAL_BOUNDARY.md`.
