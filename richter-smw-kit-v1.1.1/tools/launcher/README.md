# Launcher shims

The launcher lives in `tools/forge.py` (`launch` subcommand); `play.cmd` and
`launch.cmd` (Windows) plus `play.sh` and `launch.sh` (Linux) are thin
entry-point wrappers that pass all arguments through.

```
Windows (cmd / double-click)            Linux (POSIX sh)
setup.cmd [options]                     ./setup.sh [options]
setup.cmd --disc PATH --rom PATH        ./setup.sh --disc PATH --rom PATH
play.cmd                                ./play.sh
play.cmd --safe                         ./play.sh --safe
play.cmd --trace                        ./play.sh --trace
play.cmd --dry-run                      ./play.sh --dry-run
play.cmd --smoke                        ./play.sh --smoke
doctor.cmd                              ./doctor.sh
```

- Windows defaults to `run\smw.exe` + bundled `SDL2.dll`.
- Linux defaults to `run/smw` (links system SDL2).
- Full option/env/companion reference: `docs/LAUNCHER.md`.
- Exit codes: `0` success; `2` missing/invalid run files; `3` already running;
  `4`/`5` companion/game start failure; game exit code is propagated.
