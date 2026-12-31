# Launcher reference

Entry points: `play.cmd` / `launch.cmd` on Windows, `play.sh` / `launch.sh`
on Linux. All of them call:

```
python tools/forge.py launch [options]
```

(On Windows the `.cmd` shims pick `py -3` then `python`; on Linux the `.sh`
shims pick `python3` then `python`.)

The launcher resolves the kit root relative to `tools/forge.py`, so it works
from any current directory. Default game dir is `<kit>/run`.

## CLI

| Flag | Effect |
|---|---|
| `--game-dir PATH` | Run directory (default `<kit>/run`) |
| `--exe PATH` | Executable (default `<game-dir>/smw.exe` on Windows, `<game-dir>/smw` on Linux; relative = relative to game dir) |
| `--safe` | Render policy `vram=0,pal=0` instead of the default `vram=1,pal=1` |
| `--policy VALUE` | Explicit `RICHTER_POLICY` value |
| `--trace [PATH]` | Set `RICHTER_TRACE` to an absolute CSV path (default `logs/play-<ts>/richter_trace.csv`; never a bare `1`) |
| `--companion "cmd …"` | Extra companion command (repeatable; shell-split) |
| `--config PATH` | `launch.json` path (default `<kit>/launch.json`) |
| `--dev-env` | Also set `RICHTER_DEV_ENV=1` (diagnostics only) |
| `--dry-run` | Print the plan, start nothing |
| `--smoke` | Start the game, require it alive after ~5 s, stop only that child, print PASS/FAIL |

## Preflight & single instance

Before starting, the launcher verifies the executable (`smw.exe` on Windows,
`smw` on Linux), `smw_assets.dat`, `smw.sfc`, `smw.ini`, and `sfx/` (30 pinned
IDs; a shortfall warns). On Windows it also requires `SDL2.dll`; on Linux SDL2
comes from the system dynamic loader. If `run/kit-build.json` exists,
executable/`smw_assets.dat` hashes are compared against it (mismatch =
warning).

A per-run-dir lock file (`.play.lock`, storing the launcher PID) prevents a
second instance; a stale lock whose PID is dead is ignored. On Linux PIDs are
checked via `/proc`; on Windows via the Win32 process API. The launcher never
kills processes by image name — it only terminates PIDs it started itself
(SIGTERM with a SIGKILL fallback on Linux; `TerminateProcess` on Windows).

## Environment contract (sanitized)

The game/companion environment is built from scratch: ambient `RICHTER_*`,
`SOTN_*`, `PYTHON*`, and `SDL_*` variables are stripped.

- **Windows:** only essential Windows variables are kept (`PATH`,
  `SystemRoot`, `TEMP`, user profile/appdata, `PATHEXT`, etc.).
- **Linux:** essential POSIX/desktop variables are kept (`PATH`, `HOME`,
  `USER`, `LOGNAME`, `SHELL`, `TERM`, `TMPDIR`, locale/`TZ`, `DISPLAY`,
  `WAYLAND_DISPLAY`, `XAUTHORITY`, `XDG_RUNTIME_DIR`, XDG session type/desktop,
  `DBUS_SESSION_BUS_ADDRESS`, and PulseAudio/PipeWire variables).

The launcher then sets:

- `RICHTER_RUN_MINE=1`, `RICHTER_OWN=1`
- `RICHTER_POLICY=vram=1,pal=1` (or `--safe`/`--policy` value)
- `RICHTER_TRACE=<absolute path>` only when `--trace` is given
- no dev/test variables unless `--dev-env`

## `launch.json` companions

```jsonc
{
  "companions": [
    {
      "name": "capture",            // label used in logs
      "enabled": true,              // false = skip entirely
      "phase": "with",              // pre | with | post
      "command": ["{python}", "tools/capture.py"],  // argv array (preferred)
      "cwd": "{game_dir}",          // default: game dir
      "env": { "KEY": "value" },    // extra env for this companion
      "required": false,            // true = failure aborts launch (pre/with)
      "grace": 2                    // seconds to wait after start (with phase)
    }
  ]
}
```

- `pre`: one-shot run to completion before the game starts.
- `with`: started before the game, stopped (tracked PID only) after it exits.
- `post`: one-shot run after the game exits.
- Placeholders `{python}`, `{root}`, `{game_dir}`, `{log_dir}` are substituted
  in `command`, `cwd`, and `env` values.
- `command` may also be a string (split with shell rules), but argv arrays
  are preferred — no quoting surprises. Use forward slashes or platform-
  native relative paths; the default `cwd` is the game directory (`run/`).
- The shipped `launch.json` has `"companions": []`; `launch.example.json`
  shows a disabled example you can copy and enable.

Companion stdout/stderr goes to `logs/play-<timestamp>/companion-<name>.log`;
game stdout/stderr to `logs/play-<timestamp>/game.log`. The launcher prints
the log directory on failure and propagates the game's exit code.
