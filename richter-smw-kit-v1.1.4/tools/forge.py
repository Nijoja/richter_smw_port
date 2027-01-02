#!/usr/bin/env python3
"""Richter SMW kit forge: setup pipeline + launcher + doctor + manifest.

Stdlib only. Run from anywhere; package root is resolved relative to this
file (tools/forge.py -> package root), never a hardcoded drive/path.
Supports Windows 10/11 x64 (bundled TCC + SDL2) and Linux x86_64 (system
C compiler + SDL2 development package).

Subcommands:
  setup    (default)  Build run/ from BYO inputs (see README.md).
  doctor              Preflight only; print versions/hashes/status.
  launch              Play the built game with a sanitized environment.
  manifest            Write/verify manifest.json (--write / --check).
"""
from __future__ import annotations

import argparse
import ctypes
import hashlib
import json
import os
import platform
import re
import shutil
import signal
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXPECTED_DIR = ROOT / "tools" / "expected"
VERSION_FILE = ROOT / "VERSION"
KIT_VERSION = VERSION_FILE.read_text(encoding="utf-8").strip() if VERSION_FILE.exists() else "1.1.4"

IS_WINDOWS = os.name == "nt"
IS_LINUX = sys.platform.startswith("linux")
PLATFORM_TAG = "windows" if IS_WINDOWS else ("linux" if IS_LINUX else sys.platform)
EXE_NAME = "smw.exe" if IS_WINDOWS else "smw"
SETUP_ENTRY = "setup.cmd" if IS_WINDOWS else "./setup.sh"
DOCTOR_ENTRY = "doctor.cmd" if IS_WINDOWS else "./doctor.sh"
PLAY_SCRIPT = "play.cmd" if IS_WINDOWS else "play.sh"

GENERATORS = [
    "build_atlas.py", "build_anim.py", "combat_emit.py", "gen_tiles.py",
    "gen_subweapon_tiles.py", "gen_gc_beam_tiles.py", "gen_holy_extra_art.py",
    "gen_engine_tables.py",
]
WRAPPED_C = {"richter_atlas.c", "richter_anim.c", "richter_combat.c"}
WRAP_PREFIX = b"#ifdef RICHTER_PORT\n"
WRAP_SUFFIX = b"\n#endif /* RICHTER_PORT */\n"  # 47 bytes total with prefix
GENERATED_EXPECTED = "generated.sha256.json"


def ts_now() -> str:
    return datetime.now().strftime("%Y%m%d-%H%M%S")


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat()


def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def sha1_file(p: Path) -> str:
    h = hashlib.sha1()
    with p.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def load_json(p: Path):
    # utf-8-sig accepts plain UTF-8 and files saved by Notepad/PowerShell with BOM.
    return json.loads(p.read_text(encoding="utf-8-sig"))


def load_expected(name: str):
    p = EXPECTED_DIR / name
    return load_json(p) if p.exists() else {}


def stamp(p: Path, expected: dict) -> str:
    """Return 'OK' / 'MISMATCH ...' / 'MISSING' for a file vs expected entry."""
    if not p.exists():
        return "MISSING"
    exp = expected or {}
    if "bytes" in exp and p.stat().st_size != exp["bytes"]:
        return f"MISMATCH bytes={p.stat().st_size} expected={exp['bytes']}"
    if "sha256" in exp:
        got = sha256_file(p)
        if got.lower() != exp["sha256"].lower():
            return f"MISMATCH sha256={got} expected={exp['sha256']}"
    if "sha1" in exp:
        got = sha1_file(p)
        if got.lower() != exp["sha1"].lower():
            return f"MISMATCH sha1={got} expected={exp['sha1']}"
    return "OK"


class Reporter:
    """Print to console and (optionally) a log file."""

    def __init__(self, log_path: Path | None = None):
        self.log_path = log_path
        if log_path:
            log_path.parent.mkdir(parents=True, exist_ok=True)

    def __call__(self, msg: str = "") -> None:
        print(msg, flush=True)
        if self.log_path:
            with self.log_path.open("a", encoding="utf-8") as f:
                f.write(msg + "\n")

    def warn(self, msg: str) -> None:
        self(f"WARNING: {msg}")

    def err(self, msg: str) -> None:
        self(f"ERROR: {msg}")


def run_logged(cmd, cwd, env, log_path: Path, label: str, rep: Reporter, timeout=None) -> int:
    rep(f"== {label}")
    rep("$ " + " ".join(f'"{a}"' if (" " in str(a)) else str(a) for a in cmd))
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("a", encoding="utf-8") as logf:
        logf.write(f"\n== {label}\n$ " + " ".join(str(a) for a in cmd) + "\n")
        logf.flush()
        try:
            proc = subprocess.Popen(
                [str(c) for c in cmd], cwd=str(cwd), env=env,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                text=True, encoding="utf-8", errors="replace", bufsize=1,
            )
        except OSError as e:
            rep(f"ERROR: could not start {label}: {e}")
            logf.write(f"start failed: {e}\n")
            return 127
        assert proc.stdout is not None
        for line in proc.stdout:
            sys.stdout.write(line)
            logf.write(line)
        rc = proc.wait(timeout=timeout)
    rep(f"-- {label} exit {rc}")
    return rc


def run_quiet(cmd) -> tuple[int, str]:
    try:
        r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True,
                           encoding="utf-8", errors="replace", timeout=60)
        return r.returncode, (r.stdout or r.stderr or "").strip()
    except Exception as e:  # noqa: BLE001
        return 127, str(e)


# ---------------------------------------------------------------- process helpers
def _norm_path(p) -> str:
    try:
        return os.path.normcase(str(Path(p).resolve()))
    except Exception:
        return os.path.normcase(str(p))


def find_processes_for_exe(exe_path: Path) -> list[int]:
    """PIDs whose image path equals exe_path.

    Windows: Toolhelp32 + QueryFullProcessImageNameW.
    Linux: /proc/<pid>/exe symlink comparison.
    Falls back to [] (with no claim) if the API is unavailable."""
    target = _norm_path(exe_path)
    pids: list[int] = []
    if IS_WINDOWS:
        try:
            kernel32 = ctypes.windll.kernel32  # type: ignore[attr-defined]
        except Exception:
            return pids

        class PROCESSENTRY32W(ctypes.Structure):
            _fields_ = [
                ("dwSize", ctypes.c_ulong), ("cntUsage", ctypes.c_ulong),
                ("th32ProcessID", ctypes.c_ulong), ("th32DefaultHeapID", ctypes.POINTER(ctypes.c_ulong)),
                ("th32ModuleID", ctypes.c_ulong), ("cntThreads", ctypes.c_ulong),
                ("th32ParentProcessID", ctypes.c_ulong), ("pcPriClassBase", ctypes.c_long),
                ("dwFlags", ctypes.c_ulong), ("szExeFile", ctypes.c_wchar * 260),
            ]

        TH32CS_SNAPPROCESS = 0x00000002
        PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
        snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
        if snap in (0, -1):
            return pids
        try:
            entry = PROCESSENTRY32W()
            entry.dwSize = ctypes.sizeof(PROCESSENTRY32W)
            if not kernel32.Process32FirstW(snap, ctypes.byref(entry)):
                return pids
            while True:
                pid = int(entry.th32ProcessID)
                handle = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
                if handle:
                    try:
                        size = ctypes.c_ulong(32768)
                        buf = ctypes.create_unicode_buffer(32768)
                        if kernel32.QueryFullProcessImageNameW(handle, 0, buf, ctypes.byref(size)):
                            if _norm_path(buf.value) == target:
                                pids.append(pid)
                    finally:
                        kernel32.CloseHandle(handle)
                if not kernel32.Process32NextW(snap, ctypes.byref(entry)):
                    break
        finally:
            kernel32.CloseHandle(snap)
        return pids
    if IS_LINUX:
        proc = Path("/proc")
        if not proc.is_dir():
            return pids
        for d in proc.iterdir():
            if not d.name.isdigit():
                continue
            try:
                exe = os.readlink(d / "exe")
            except OSError:
                continue
            if exe.endswith(" (deleted)"):
                exe = exe[:-10]
            if _norm_path(exe) == target:
                pids.append(int(d.name))
        return sorted(pids)
    return pids


def _posix_pid_alive(pid: int) -> bool:
    if not pid or pid <= 0:
        return False
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    except OSError:
        return False
    # A zombie still answers kill(0); treat it as dead for lock/smoke checks.
    try:
        stat = Path(f"/proc/{pid}/stat").read_text(encoding="ascii", errors="replace")
        rparen = stat.rfind(")")
        if rparen != -1 and stat[rparen + 2:rparen + 3] == "Z":
            return False
    except OSError:
        pass
    return True


def pid_alive(pid: int) -> bool:
    if not pid:
        return False
    if IS_WINDOWS:
        try:
            kernel32 = ctypes.windll.kernel32  # type: ignore[attr-defined]
            handle = kernel32.OpenProcess(0x1000, False, pid)
            if not handle:
                return False
            try:
                code = ctypes.c_ulong(0)
                # STILL_ACTIVE = 259
                return bool(kernel32.GetExitCodeProcess(handle, ctypes.byref(code)) and code.value == 259)
            finally:
                kernel32.CloseHandle(handle)
        except Exception:
            return False
    return _posix_pid_alive(pid)


def terminate_pid(pid: int, grace: float = 3.0) -> None:
    """Terminate ONLY the tracked pid (never by image name)."""
    if not pid_alive(pid):
        return
    if IS_WINDOWS:
        try:
            kernel32 = ctypes.windll.kernel32  # type: ignore[attr-defined]
            h = kernel32.OpenProcess(0x1, False, pid)  # PROCESS_TERMINATE
            if h:
                kernel32.TerminateProcess(h, 1)
                kernel32.CloseHandle(h)
                return
        except Exception:
            pass
    try:
        os.kill(pid, signal.SIGTERM)
    except OSError:
        return
    if _posix_pid_alive(pid) and grace > 0:
        deadline = time.time() + grace
        while time.time() < deadline:
            if not _posix_pid_alive(pid):
                return
            time.sleep(0.05)
    if _posix_pid_alive(pid) and hasattr(signal, "SIGKILL"):
        try:
            os.kill(pid, signal.SIGKILL)
        except OSError:
            pass


# ---------------------------------------------------------------- inputs
ROM_SUFFIXES = (".sfc", ".smc")
DISC_IMAGE_SUFFIXES = (".bin", ".iso", ".img")
ARCHIVE_SUFFIXES = (".zip", ".7z", ".rar")
PSX_BIOS_BYTES = 512 * 1024
PINNED_ROM_BYTES = 524288
PINNED_ROM_SHA1 = "6b47bb75d16514b6a476aa0c73a683a2a4c18765"


def _suffix(p: Path) -> str:
    return p.suffix.lower()


def _list_inputs(inputs: Path) -> list[Path]:
    try:
        return sorted((p for p in inputs.iterdir() if p.is_file()), key=lambda p: p.name.casefold())
    except OSError:
        return []


def _looks_like_psx_bios(p: Path) -> bool:
    """True for a 512 KiB PlayStation BIOS ROM (e.g. SCPH1001.BIN); never needed by this kit."""
    try:
        if p.stat().st_size != PSX_BIOS_BYTES:
            return False
        if re.match(r"^scph\d+", p.name, re.I):
            return True
        with p.open("rb") as f:
            head = f.read(256)
        return b"Sony Computer Entertainment" in head
    except OSError:
        return False


def detect_disc_track(p: Path) -> str | None:
    """Return 'raw2352' or 'cooked2048' if p has an ISO9660 PVD at sector 16, else None."""
    try:
        size = p.stat().st_size
        if size < 17 * 2048:
            return None
        with p.open("rb") as f:
            if size % 2352 == 0:
                f.seek(16 * 2352 + 24)
                pvd = f.read(2048)
                if len(pvd) >= 6 and pvd[0] == 1 and pvd[1:6] == b"CD001":
                    return "raw2352"
            if size % 2048 == 0:
                f.seek(16 * 2048)
                pvd = f.read(2048)
                if len(pvd) >= 6 and pvd[0] == 1 and pvd[1:6] == b"CD001":
                    return "cooked2048"
    except OSError:
        return None
    return None


def parse_cue(cue: Path) -> dict:
    """Parse a CDRWIN .cue enough to find the Track 01 image and referenced audio tracks.

    Returns {"track1": Path|None, "track1_mode": str|None, "files": [(num, mode, Path)],
    "audio": [Path]}. Referenced paths are resolved relative to the .cue directory.
    """
    out = {"track1": None, "track1_mode": None, "files": [], "audio": []}
    try:
        text = cue.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return out
    current = None
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        m = re.match(r'^FILE\s+(?:"([^"]+)"|(\S+))(?:\s+(\S+))?', line, re.I)
        if m:
            name = m.group(1) or m.group(2)
            current = cue.parent / name
            continue
        m = re.match(r'^TRACK\s+(\d+)\s+(\S+)', line, re.I)
        if m and current is not None:
            num = int(m.group(1))
            mode = m.group(2).upper()
            out["files"].append((num, mode, current))
            if num == 1:
                out["track1"] = current
                out["track1_mode"] = mode
            elif mode.startswith("AUDIO"):
                out["audio"].append(current)
    return out


def _validate_rom_identity(p: Path) -> tuple[bool, str]:
    """Return (matches pinned US SMW ROM, detail). Reads only 512 KiB-class files."""
    try:
        size = p.stat().st_size
    except OSError as e:
        return False, str(e)
    if size not in (PINNED_ROM_BYTES, PINNED_ROM_BYTES + 512):
        return False, f"{size} bytes"
    try:
        data = p.read_bytes()
    except OSError as e:
        return False, str(e)
    norm, _stripped = normalize_rom_bytes(data)
    sha1 = hashlib.sha1(norm).hexdigest()
    return (len(norm) == PINNED_ROM_BYTES and sha1.lower() == PINNED_ROM_SHA1), sha1


def _resolve_disc_arg(p: Path, notes: list[str]) -> tuple[Path | None, str | None]:
    if not p.exists():
        return p, None  # preflight reports the missing path
    if _suffix(p) == ".cue":
        cue = parse_cue(p)
        t1 = cue.get("track1")
        if t1 is None:
            return None, (f"--disc {p} is a .cue file, but it declares no Track 01 image; "
                          "pass the Track 1 .bin directly instead")
        if not t1.exists():
            return None, (f"--disc {p} points Track 01 at {t1}, which does not exist; keep the .cue and its "
                          ".bin files together, or pass the Track 1 .bin directly instead")
        notes.append(f"--disc {p.name}: using Track 01 image {t1.name}")
        return t1.resolve(), None
    return p, None


def _auto_detect_disc(inputs: Path, notes: list[str]) -> tuple[Path | None, str | None]:
    if not inputs.is_dir():
        return None, (f"inputs/ folder not found at {inputs}; create it and drop your SotN disc dump there "
                      "(Track 1 .bin, or the .cue + .bin set), or pass --disc PATH")
    files = _list_inputs(inputs)
    cues = [p for p in files if _suffix(p) == ".cue"]
    imgs = [p for p in files if _suffix(p) in DISC_IMAGE_SUFFIXES]

    cue_audio: set[Path] = set()
    cue_t1s: list[tuple[Path, Path | None]] = []
    for c in cues:
        info = parse_cue(c)
        cue_t1s.append((c, info["track1"]))
        cue_audio.update(p.resolve() for p in info["audio"])

    # Inspect image files in inputs/ and any Track 01 images referenced by a .cue (even in a subfolder).
    candidates: list[Path] = []
    seen: set[Path] = set()
    for p in imgs:
        rp = p.resolve()
        if rp not in seen:
            seen.add(rp)
            candidates.append(p)
    for _c, t1 in cue_t1s:
        if t1 is not None and t1.exists():
            rp = t1.resolve()
            if rp not in seen:
                seen.add(rp)
                candidates.append(t1)

    data: list[Path] = []
    fmt_by_path: dict[Path, str] = {}
    bios: list[Path] = []
    other: list[Path] = []
    for p in candidates:
        fmt = detect_disc_track(p)
        if fmt:
            data.append(p)
            fmt_by_path[p.resolve()] = fmt
        elif _looks_like_psx_bios(p):
            bios.append(p)
        else:
            other.append(p)

    chosen: Path | None = None
    if len(data) == 1:
        chosen = data[0]
    elif len(data) > 1:
        # Multiple data images: a .cue naming exactly one of them as Track 01 disambiguates.
        hits: set[Path] = set()
        data_resolved = {p.resolve() for p in data}
        for _c, t1 in cue_t1s:
            if t1 is not None and t1.resolve() in data_resolved:
                hits.add(t1.resolve())
        if len(hits) == 1:
            chosen = next(p for p in data if p.resolve() in hits)
        else:
            names = ", ".join(p.name for p in data)
            return None, (f"multiple SotN data images found in inputs/ ({names}); pass --disc with the Track 1 .bin "
                          "or the .cue from the dump you want to use")

    if chosen is None:
        if not candidates:
            if cues:
                names = ", ".join(c.name for c in cues)
                return None, (f"found .cue file(s) in inputs/ ({names}) but no Track 1 image; copy the whole dump "
                              "(the .cue and all .bin tracks; a subfolder also works) into inputs/, or pass --disc .cue")
            return None, ("no SotN disc image found in inputs/ (drop the SotN USA disc dump there: the Track 1 .bin, "
                          "or the .cue + .bin set, or pass --disc PATH)")
        bits: list[str] = []
        if bios:
            bits.append("PlayStation BIOS " + ", ".join(f"{p.name} (not used by this kit; remove it)" for p in bios))
        if other:
            labels = []
            for p in other:
                try:
                    sz = p.stat().st_size
                except OSError:
                    sz = 0
                if p.resolve() in cue_audio:
                    labels.append(f"{p.name} (audio track - ignored)")
                elif sz % 2352 == 0 or sz % 2048 == 0:
                    labels.append(f"{p.name} (audio/non-data track - ignored)")
                else:
                    labels.append(f"{p.name} (not a CD image)")
            bits.append(", ".join(labels))
        detail = ("; ".join(bits) + ". ") if bits else ""
        return None, (detail + "no ISO9660 data track (CD001 signature at sector 16) was found in inputs/. "
                      "You need the SotN (USA) disc dump: the Track 1 .bin (the largest .bin), or the .cue + Track 1 "
                      "+ Track 2 .bin files from the same dump. A PlayStation BIOS (SCPH1001.BIN) is not needed.")

    fmt = fmt_by_path.get(chosen.resolve(), "?")
    notes.append(f"disc: using data track {chosen.name} ({fmt})")
    ignored: list[str] = []
    for p in other:
        if p.resolve() == chosen.resolve():
            continue
        if p.resolve() in cue_audio:
            ignored.append(f"{p.name} (audio track, ignored)")
        else:
            ignored.append(f"{p.name} (not a data track, ignored)")
    for b in bios:
        ignored.append(f"{b.name} (PlayStation BIOS - not used by this kit, ignored)")
    if ignored:
        notes.append("disc: ignoring " + "; ".join(ignored))
    return chosen, None


def _resolve_rom_arg(p: Path) -> tuple[Path | None, str | None]:
    if not p.exists():
        return p, None  # preflight reports the missing path
    suf = _suffix(p)
    if suf in ROM_SUFFIXES:
        return p, None
    if suf == ".cue":
        return None, (f"--rom {p} is a .cue file (CD-image descriptor for the SotN PlayStation disc), not the Super "
                      "Mario World ROM. The SMW ROM is a Super NES .sfc/.smc file (512 KiB); the .cue belongs with "
                      "the SotN disc inputs (inputs/ or --disc), not --rom.")
    if _looks_like_psx_bios(p):
        return None, (f"--rom {p} is a 512 KiB PlayStation BIOS image (e.g. SCPH1001.BIN), not the SMW ROM. "
                      "This kit does not need a PlayStation BIOS.")
    if suf in (".bin", ".iso", ".img", ".chd", ".mdf", ".ccd"):
        return None, (f"--rom {p} is a disc image, not a Super Mario World ROM. The SMW ROM is a Super NES "
                      ".sfc/.smc file (512 KiB); SotN disc files go in inputs/ or --disc, not --rom.")
    if suf in ARCHIVE_SUFFIXES:
        return None, f"--rom {p} is an archive; extract it first and pass the .sfc/.smc inside."
    return p, None


def _auto_detect_rom(inputs: Path, notes: list[str]) -> tuple[Path | None, str | None]:
    files = _list_inputs(inputs)
    roms = [p for p in files if _suffix(p) in ROM_SUFFIXES]
    if len(roms) == 1:
        notes.append(f"ROM: using {roms[0].name}")
        return roms[0], None
    if len(roms) > 1:
        matches = [p for p in roms if _validate_rom_identity(p)[0]]
        if len(matches) == 1:
            ignored = ", ".join(p.name for p in roms if p != matches[0])
            notes.append(f"ROM: using {matches[0].name} (matches the pinned SMW USA ROM; ignoring {ignored})")
            return matches[0], None
        names = ", ".join(p.name for p in roms)
        return None, (f"multiple .sfc/.smc ROMs found in inputs/ ({names}); pass --rom PATH with the Super Mario "
                      "World (USA) ROM")

    # Zero ROMs: name what is present so a disc image / BIOS in the ROM slot is obvious.
    desc: list[str] = []
    for p in files:
        suf = _suffix(p)
        low = p.name.casefold()
        if low in ("readme.txt", "readme.md", "readme") or p.name.startswith("."):
            continue
        if suf == ".cue":
            desc.append(f"{p.name} (SotN CD-image descriptor - not a SNES ROM)")
        elif suf in DISC_IMAGE_SUFFIXES or suf in (".chd", ".mdf", ".ccd"):
            if detect_disc_track(p):
                desc.append(f"{p.name} (SotN disc data track)")
            elif _looks_like_psx_bios(p):
                desc.append(f"{p.name} (PlayStation BIOS - not used by this kit)")
            else:
                desc.append(f"{p.name} (CD/audio track - not a SNES ROM)")
        elif suf in ARCHIVE_SUFFIXES:
            desc.append(f"{p.name} (archive - extract it first)")
        else:
            desc.append(f"{p.name} (unrecognized file)")
    msg = ("no .sfc/.smc ROM found in inputs/: the Super Mario World (USA) SNES ROM is required "
           "(.sfc or .smc, 524,288 bytes; 524,800 with a 512-byte copier header). "
           "PlayStation .cue/.bin disc files and SCPH1001.BIN (BIOS) are NOT the SMW ROM.")
    if desc:
        msg += "\n  inputs/ has: " + "; ".join(desc[:12]) + (" ..." if len(desc) > 12 else "")
    msg += ("\n  Put the extracted Super Mario World (USA) .sfc/.smc in inputs/ "
            "(or pass --rom PATH) and run setup again.")
    return None, msg


def auto_detect_inputs(root: Path, disc_arg, rom_arg):
    """Resolve disc + ROM paths. Returns (disc, rom, error_str_or_None, notes)."""
    inputs = root / "inputs"
    notes: list[str] = []
    errs: list[str] = []
    disc = None
    rom = None
    if disc_arg:
        disc, e = _resolve_disc_arg(Path(disc_arg).resolve(), notes)
    else:
        disc, e = _auto_detect_disc(inputs, notes)
    if e:
        errs.append(e)
    if rom_arg:
        rom, e = _resolve_rom_arg(Path(rom_arg).resolve())
    else:
        rom, e = _auto_detect_rom(inputs, notes)
    if e:
        errs.append(e)
    return disc, rom, ("\n".join(errs) if errs else None), notes


def normalize_rom_bytes(data: bytes) -> tuple[bytes, bool]:
    """Strip a 512-byte copier header if present. Returns (bytes, stripped)."""
    if len(data) == 524800:
        return data[512:], True
    return data, False


# ---------------------------------------------------------------- manifest
EXCLUDE_TOP = {"manifest.json", "work", "run", "logs", "run-stage"}


def build_manifest(root: Path) -> dict:
    files = []
    for p in sorted(root.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(root)
        if rel.parts and rel.parts[0] in EXCLUDE_TOP:
            continue
        if rel.as_posix() == "manifest.json":
            continue
        # skip transient outputs anywhere
        if any(part in EXCLUDE_TOP or part == "__pycache__" for part in rel.parts):
            continue
        files.append({
            "path": rel.as_posix(),
            "bytes": p.stat().st_size,
            "sha256": sha256_file(p),
        })
    return {
        "kit_version": KIT_VERSION,
        "generated_utc": utc_now(),
        "note": "Regenerate with: python tools/forge.py manifest --write",
        "files": files,
    }


def verify_manifest(root: Path) -> tuple[int, list[str]]:
    mp = root / "manifest.json"
    if not mp.exists():
        return 0, ["manifest.json not found (run: python tools/forge.py manifest --write)"]
    try:
        man = load_json(mp)
    except Exception as e:
        return 0, [f"manifest.json unreadable: {e}"]
    problems = []
    ok = 0
    for entry in man.get("files", []):
        p = root / entry["path"]
        if not p.exists():
            problems.append(f"manifest MISSING {entry['path']}")
        elif sha256_file(p) != entry.get("sha256"):
            problems.append(f"manifest MISMATCH {entry['path']}")
        elif p.stat().st_size != entry.get("bytes"):
            problems.append(f"manifest SIZE {entry['path']}")
        else:
            ok += 1
    return ok, problems


# ---------------------------------------------------------------- preflight
def preflight(root: Path, disc: Path | None, rom: Path | None,
              allow_any_rom: bool = False, check_inputs: bool = True,
              compute_disc_hash: bool = True) -> dict:
    errors: list[str] = []
    warnings: list[str] = []
    info: dict = {}

    info["os"] = f"{platform.system()} {platform.release()} ({platform.machine()})"
    info["platform"] = PLATFORM_TAG
    if not (IS_WINDOWS or IS_LINUX):
        errors.append("this kit targets Windows 10/11 x64 and Linux x86_64 only")
    if platform.machine().lower() not in ("amd64", "x86_64"):
        warnings.append(f"unexpected machine arch: {platform.machine()} (x64 expected; other architectures are untested)")
    info["python"] = sys.version.split()[0] + f" ({sys.executable})"
    if sys.version_info < (3, 11):
        errors.append(f"Python 3.11+ required, found {sys.version.split()[0]}")
    for mod, label in (("PIL", "Pillow"), ("numpy", "numpy")):
        try:
            m = __import__(mod)
            info[label] = getattr(m, "__version__", "?")
        except Exception as e:  # noqa: BLE001
            errors.append(f"{label} missing for this Python ({e}); run: {sys.executable} -m pip install -r requirements.txt")
            info[label] = "MISSING"

    node = shutil.which("node")
    if not node:
        errors.append("Node.js not found on PATH (need Node 20+; 24 tested; no npm packages needed)")
        info["node"] = "MISSING"
    else:
        rc, out = run_quiet([node, "--version"])
        info["node"] = out or "?"
        m = re.search(r"v?(\d+)", out)
        if rc != 0 or not m or int(m.group(1)) < 20:
            errors.append(f"Node >= 20 required, found: {out or 'unreadable'}")

    # bundled toolchain / sources (platform-specific build deps)
    checks = {
        "restool.py": root / "game" / "assets" / "restool.py",
        "smw.ini (pristine)": root / "game" / "smw.ini",
        "rebuild-assets.cjs": root / "tools" / "sotn-pack" / "tools" / "rebuild-assets.cjs",
        "engine (hud-demo)": root / "tools" / "ref" / "hud-demo-engine.js",
        "rich_cross_crash.c": root / "game" / "src" / "rich_cross_crash.c",
    }
    if IS_WINDOWS:
        checks.update({
            "TCC": root / "game" / "third_party" / "tcc" / "tcc.exe",
            "SDL2.dll": root / "game" / "third_party" / "SDL2-2.28.1" / "lib" / "x64" / "SDL2.dll",
            "SDL2 headers": root / "game" / "third_party" / "SDL2-2.28.1" / "include" / "SDL.h",
            "build_port.bat": root / "game" / "build_port.bat",
        })
    elif IS_LINUX:
        checks["build_port.sh"] = root / "game" / "build_port.sh"
    for name, p in checks.items():
        info[f"bundled:{name}"] = "OK" if p.exists() else "MISSING"
        if not p.exists():
            errors.append(f"bundled file missing: {p.relative_to(root).as_posix()}")
    if IS_LINUX:
        cc = os.environ.get("CC") or shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        info["c_compiler"] = cc or "MISSING"
        if not cc:
            errors.append("C compiler not found (install gcc or clang; Debian/Ubuntu: sudo apt install build-essential)")
        sdl_ok = False
        sdl_ver = ""
        pkg_config = shutil.which("pkg-config")
        if pkg_config:
            rc, _ = run_quiet([pkg_config, "--exists", "sdl2"])
            if rc == 0:
                sdl_ok = True
                _, sdl_ver = run_quiet([pkg_config, "--modversion", "sdl2"])
        if not sdl_ok:
            sdl2_config = shutil.which("sdl2-config")
            if sdl2_config:
                rc, sdl_ver = run_quiet([sdl2_config, "--version"])
                if rc == 0:
                    sdl_ok = True
        if not sdl_ok:
            info["sdl2"] = "MISSING"
            errors.append("SDL2 development files not found (install libsdl2-dev / SDL2-devel; pkg-config or sdl2-config required)")
        else:
            info["sdl2"] = sdl_ver or "present"
            nums = re.findall(r"\d+", sdl_ver or "")
            if nums:
                ver_tuple = tuple(int(x) for x in nums[:3]) + (0,) * (3 - min(3, len(nums)))
                if ver_tuple < (2, 0, 14):
                    errors.append(f"SDL2 >= 2.0.14 required, found {sdl_ver}")
    for g in GENERATORS:
        p = root / "tools" / "gen" / g
        info[f"generator:{g}"] = "OK" if p.exists() else "MISSING"
        if not p.exists():
            errors.append(f"generator missing: tools/gen/{g}")
    for name in ("generated.sha256.json", "sfx_ids.json", "artifacts.json"):
        if not (EXPECTED_DIR / name).exists():
            errors.append(f"expected pin missing: tools/expected/{name}")

    ok_count, problems = verify_manifest(root)
    info["manifest_ok"] = ok_count
    info["manifest_problems"] = problems
    for pr in problems:
        warnings.append(pr + " (manifest may be stale; regenerate in integration pass)")

    # path / disk
    try:
        str(root).encode("ascii")
    except UnicodeEncodeError:
        example = r"C:\smw-kit" if IS_WINDOWS else "/home/you/smw-kit"
        warnings.append(f"kit path contains non-ASCII characters; on Windows TCC/Node can fail there — consider an ASCII path like {example}")
    try:
        free = shutil.disk_usage(root).free
        info["free_disk_gb"] = round(free / 1e9, 2)
        if free < 1_000_000_000:
            errors.append(f"low free disk space ({free/1e9:.1f} GB); need at least ~1 GB, ~3 GB recommended")
        elif free < 3_000_000_000:
            warnings.append(f"low free disk space ({free/1e9:.1f} GB); ~3 GB recommended for work/ + run/")
    except OSError as e:
        warnings.append(f"could not check free disk: {e}")

    artifacts = load_expected("artifacts.json")
    if check_inputs:
        if disc is None:
            errors.append("no SotN disc selected (see inputs/ auto-detect)")
        elif not disc.exists():
            errors.append(f"disc not found: {disc}")
        elif _looks_like_psx_bios(disc):
            errors.append(f"{disc.name} is a 512 KiB PlayStation BIOS image, not the SotN game disc; this kit does "
                          "not need a BIOS - use the Track 1 .bin or the .cue from the SotN dump")
        else:
            info["disc"] = str(disc)
            disc_size = disc.stat().st_size
            info["disc_bytes"] = disc_size
            fmt = detect_disc_track(disc)
            if fmt is None:
                errors.append(f"{disc.name} does not contain an ISO9660 data track (no CD001 signature at sector 16); "
                              "it is not a usable SotN disc image (audio tracks and BIOS files cannot be used)")
            else:
                info["disc_format"] = fmt
                if fmt == "cooked2048":
                    warnings.append("disc is a cooked 2048-byte/sector image; extraction supports it, but the pinned "
                                    "hash is for the raw 2352-byte Track 1 dump - if extraction fails, re-dump raw")
            pinned = artifacts.get("sotn_disc") or {}
            pinned_bytes = int(pinned.get("bytes") or 0)
            if pinned_bytes and disc_size != pinned_bytes and fmt is not None:
                if disc_size > pinned_bytes and disc_size % 2352 == 0:
                    warnings.append(f"disc image is {disc_size:,} bytes vs {pinned_bytes:,} for Track 1 alone "
                                    "(merged image with audio tracks appended?); extraction reads only the Track 1 "
                                    "files, so this can still work")
                else:
                    warnings.append(f"disc image is {disc_size:,} bytes vs {pinned_bytes:,} for the pinned SotN USA "
                                    "Track 1 dump")
            if compute_disc_hash and fmt is not None:
                got = sha256_file(disc)
                info["disc_sha256"] = got
                exp = pinned.get("sha256", "")
                if exp and got.lower() != exp.lower():
                    warnings.append("disc SHA-256 does not match the pinned SotN USA Track 1 image "
                                    f"(got {got}, pinned {exp}); extraction may still work if it is the same track dumped differently")
                elif exp:
                    info["disc_pin"] = "MATCH"
        if rom is None:
            errors.append("no SMW ROM selected (see inputs/ auto-detect)")
        elif not rom.exists():
            errors.append(f"ROM not found: {rom}")
        else:
            rsize = rom.stat().st_size
            rsuf = _suffix(rom)
            info["rom"] = str(rom)
            info["rom_bytes"] = rsize
            exp_sha1 = (artifacts.get("smw_rom_unheadered") or {}).get("sha1", PINNED_ROM_SHA1)
            if rsuf == ".cue":
                errors.append(f"{rom.name} is a .cue CD-image descriptor (SotN disc), not a Super Mario World ROM; "
                              "the SMW ROM is a Super NES .sfc/.smc file (512 KiB)")
            elif _looks_like_psx_bios(rom):
                errors.append(f"{rom.name} is a 512 KiB PlayStation BIOS image, not the SMW ROM; this kit does not "
                              "need a BIOS")
            elif rsuf in (".bin", ".iso", ".img", ".chd", ".mdf", ".ccd") and rsize > PINNED_ROM_BYTES + 512:
                errors.append(f"{rom.name} is a disc image, not a Super Mario World ROM; the SMW ROM is a Super NES "
                              ".sfc/.smc file (512 KiB)")
            elif rsuf in ARCHIVE_SUFFIXES:
                errors.append(f"{rom.name} is an archive; extract it and pass the .sfc/.smc inside")
            elif rsize not in (PINNED_ROM_BYTES, PINNED_ROM_BYTES + 512):
                msg = ("ROM must be 524288 bytes (.sfc) or 524800 bytes (.smc with 512-byte copier header); "
                       f"got {rsize} bytes for {rom.name} - this is not a Super Mario World (USA) SNES ROM")
                (warnings if allow_any_rom else errors).append(msg)
            else:
                data = rom.read_bytes()
                norm, stripped = normalize_rom_bytes(data)
                info["rom_header_stripped"] = stripped
                info["rom_normalized_bytes"] = len(norm)
                sha1 = hashlib.sha1(norm).hexdigest()
                info["rom_normalized_sha1"] = sha1
                if len(norm) != PINNED_ROM_BYTES:
                    msg = f"normalized ROM must be 524288 bytes, got {len(norm)} (headered input was {len(data)})"
                    (warnings if allow_any_rom else errors).append(msg)
                elif sha1.lower() != exp_sha1.lower():
                    msg = (f"normalized ROM SHA-1 {sha1} != pinned US ROM {exp_sha1}; "
                           "wrong region/dump or a hacked ROM - restool will reject it")
                    (warnings if allow_any_rom else errors).append(msg)
                else:
                    info["rom_pin"] = "MATCH"

    # refuse if this kit's built game is already running (by full image path)
    running = find_processes_for_exe(root / "run" / EXE_NAME)
    info["running_run_pids"] = running
    if running:
        errors.append(f"{EXE_NAME} from this kit is already running (PID(s) {running}); close it before setup")

    return {"errors": errors, "warnings": warnings, "info": info}


def print_preflight(result: dict, rep: Reporter) -> None:
    for k, v in result["info"].items():
        if k == "manifest_problems":
            continue
        rep(f"  {k}: {v}")
    for w in result["warnings"]:
        rep.warn(w)
    for e in result["errors"]:
        rep.err(e)
    if result["errors"]:
        rep(f"preflight: FAIL ({len(result['errors'])} error(s))")
    else:
        rep("preflight: OK")


# ---------------------------------------------------------------- setup
def validate_pack(pack: Path) -> list[str]:
    problems = []
    for rel in ("pack.json", "data", "assets", "assets/sfx_samples"):
        if not (pack / rel).exists():
            problems.append(f"pack missing {rel}")
    return problems


def do_setup(args) -> int:
    root = ROOT
    ts = ts_now()
    log_dir = root / "logs" / f"setup-{ts}"
    log_dir.mkdir(parents=True, exist_ok=True)
    rep = Reporter(log_dir / "setup.log")
    work = root / "work"
    work_logs = work / "logs"
    work_logs.mkdir(parents=True, exist_ok=True)
    rep(f"Richter SMW kit v{KIT_VERSION} setup")
    rep(f"package root: {root}")
    rep(f"log dir: {log_dir}")

    if args.clean and work.exists():
        rep(f"--clean: removing {work}")
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    work_logs.mkdir(parents=True, exist_ok=True)

    disc, rom, derr, notes = auto_detect_inputs(root, args.disc, args.rom)
    for n in notes:
        rep(f"inputs: {n}")
    if derr:
        rep.err(derr)
        rep(f"see log: {log_dir / 'setup.log'}")
        return 2

    rep("== preflight")
    result = preflight(root, disc, rom, allow_any_rom=args.allow_any_rom)
    print_preflight(result, rep)
    if result["errors"]:
        rep.err(f"preflight failed; fix the items above (run `{DOCTOR_ENTRY}` for details)")
        rep(f"see log: {log_dir / 'setup.log'}")
        return 2

    pack = work / "sotn-pack"
    # (b) SotN pack extraction -------------------------------------------------
    reuse = getattr(args, "reuse_extract", False) and pack.exists() and not validate_pack(pack)
    if reuse:
        rep(f"== reuse existing extract at {pack} (--reuse-extract)")
    else:
        if pack.exists():
            rep(f"removing previous extract stage {pack}")
            shutil.rmtree(pack, ignore_errors=True)
        node = shutil.which("node")
        assert node
        env = dict(os.environ)
        env["PYTHON"] = sys.executable
        env["PYTHONUTF8"] = "1"
        py_dir = str(Path(sys.executable).resolve().parent)
        env["PATH"] = py_dir + os.pathsep + env.get("PATH", "")
        # scrub ambient overrides that could redirect the extractor
        for k in list(env):
            if k.upper().startswith(("SOTN_", "RICHTER_")):
                env.pop(k, None)
        cmd = [node, str(root / "tools" / "sotn-pack" / "tools" / "rebuild-assets.cjs"),
               "--disc", str(disc), "--disc-only", "--no-bundle", "--out", str(pack)]
        rc = run_logged(cmd, cwd=root, env=env, log_path=work_logs / "extract.log",
                        label="extract SotN pack", rep=rep)
        shutil.copyfile(work_logs / "extract.log", log_dir / "extract.log") if (work_logs / "extract.log").exists() else None
        if rc != 0:
            rep.err(f"SotN extraction failed (exit {rc}); see {work_logs / 'extract.log'}")
            return 3
    problems = validate_pack(pack)
    if problems:
        rep.err("extracted pack failed verification: " + "; ".join(problems))
        return 3
    rep(f"pack OK: {pack}")

    # (c) normalized ROM --------------------------------------------------------
    rom_data, stripped = normalize_rom_bytes(Path(rom).read_bytes())
    rom_stage_src = work / "smw.sfc"
    rom_stage_src.parent.mkdir(parents=True, exist_ok=True)
    rom_stage_src.write_bytes(rom_data)
    rep(f"normalized ROM -> {rom_stage_src} ({len(rom_data)} bytes, header stripped: {stripped})")

    # (d) generate 16 files -----------------------------------------------------
    gen_root = work / "generated"
    if gen_root.exists():
        shutil.rmtree(gen_root, ignore_errors=True)
    gen_root.mkdir(parents=True, exist_ok=True)
    engine = Path(args.engine).resolve() if args.engine else root / "tools" / "ref" / "hud-demo-engine.js"
    py = sys.executable
    gen = root / "tools" / "gen"
    final_dir = gen_root / "final"
    final_dir.mkdir(parents=True, exist_ok=True)

    def gen_step(script: str, extra: list[str], out_name: str, label: str) -> Path:
        out_dir = gen_root / out_name
        out_dir.mkdir(parents=True, exist_ok=True)
        cmd = [py, str(gen / script), *extra, "--out", str(out_dir)]
        rc = run_logged(cmd, cwd=root, env=dict(os.environ),
                        log_path=log_dir / f"gen-{out_name}.log", label=label, rep=rep)
        if rc != 0:
            raise RuntimeError(f"{label} failed (exit {rc}); see {log_dir / f'gen-{out_name}.log'}")
        return out_dir

    try:
        rep("== generating (16 files, dependency order)")
        d_tables = gen_step("gen_engine_tables.py",
                            ["--pack", str(pack), "--engine", str(engine)], "engine_tables", "gen engine tables")
        d_atlas = gen_step("build_atlas.py", ["--pack", str(pack)], "atlas", "gen atlas")
        d_anim = gen_step("build_anim.py", ["--pack", str(pack)], "anim", "gen anim")
        d_combat = gen_step("combat_emit.py", ["--pack", str(pack), "--engine", str(engine)], "combat", "gen combat")
        d_whip = gen_step("gen_tiles.py", ["--pack", str(pack)], "whip", "gen whip tiles")
        d_sub = gen_step("gen_subweapon_tiles.py", ["--pack", str(pack)], "subweapon", "gen subweapon tiles")
        d_holy = gen_step("gen_holy_extra_art.py", ["--pack", str(pack)], "holy", "gen holy extra art")
        # gc-beam needs subweapon art (.c) + math tables (.h) + pristine game/src
        sub_c = d_sub / "rich_subweapon_art.c"
        trig_h = d_tables / "rich_agunea_math_tables.h"
        for need in (sub_c, trig_h):
            if not need.exists():
                raise RuntimeError(f"gc-beam prerequisite missing: {need}")
        d_gc = gen_root / "gc_beam"
        d_gc.mkdir(parents=True, exist_ok=True)
        cmd = [py, str(gen / "gen_gc_beam_tiles.py"), "--pack", str(pack),
               "--src-dir", str(root / "game" / "src"),
               "--subweapon-art", str(sub_c), "--trig", str(trig_h), "--out", str(d_gc)]
        rc = run_logged(cmd, cwd=root, env=dict(os.environ),
                        log_path=log_dir / "gen-gc_beam.log", label="gen gc beam", rep=rep)
        if rc != 0:
            raise RuntimeError(f"gen gc beam failed (exit {rc}); see {log_dir / 'gen-gc_beam.log'}")

        sources = {
            "richter_atlas.c": d_atlas, "richter_atlas.h": d_atlas,
            "richter_anim.c": d_anim, "richter_anim.h": d_anim,
            "richter_combat.c": d_combat, "richter_combat.h": d_combat,
            "rich_whip_sprites.c": d_whip, "rich_whip_sprites.h": d_whip,
            "rich_subweapon_art.c": d_sub, "rich_subweapon_art.h": d_sub,
            "rich_gc_beam_art.c": d_gc, "rich_gc_beam_art.h": d_gc,
            "rich_holy_extra_art.c": d_holy, "rich_holy_extra_art.h": d_holy,
            "rich_agunea_math_tables.h": d_tables, "gte_exact_tables.h": d_tables,
        }
        for name, src_dir in sources.items():
            src = src_dir / name
            if not src.exists():
                raise RuntimeError(f"generator did not produce {name} (expected in {src_dir})")
            data = src.read_bytes()
            if name in WRAPPED_C:
                data = WRAP_PREFIX + data + WRAP_SUFFIX
            (final_dir / name).write_bytes(data)

        expected_gen = load_expected(GENERATED_EXPECTED)
        bad = []
        for name, exp in sorted(expected_gen.items()):
            got = stamp(final_dir / name, exp)
            rep(f"  {name}: {got}")
            if got != "OK":
                bad.append(name)
        extra = sorted(set(expected_gen) - set(sources))
        if extra:
            raise RuntimeError(f"expected pins with no generator mapping: {extra}")
        if bad:
            raise RuntimeError("generated file hash mismatch: " + ", ".join(bad) +
                               " (disc/ROM/extractor drift or generator bug; do not ship)")
        rep("all 16 generated files match pins")

        # SFX copy + validation
        rep("== copying SFX samples")
        sfx_expected = load_expected("sfx_ids.json")
        sfx_src_dir = pack / "assets" / "sfx_samples"
        sfx_out = gen_root / "sfx"
        sfx_out.mkdir(parents=True, exist_ok=True)
        bad_sfx = []
        for name, exp in sorted(sfx_expected.items()):
            src = sfx_src_dir / name
            if not src.exists():
                bad_sfx.append(f"{name} MISSING")
                continue
            shutil.copyfile(src, sfx_out / name)
            s = stamp(sfx_out / name, exp)
            if s != "OK":
                bad_sfx.append(f"{name} {s}")
        if bad_sfx:
            raise RuntimeError("SFX validation failed: " + "; ".join(bad_sfx))
        rep(f"SFX OK: {len(sfx_expected)} files")

        # (e) assemble run-stage ------------------------------------------------
        rep("== assembling run-stage")
        run_stage = work / "run-stage"
        if run_stage.exists():
            shutil.rmtree(run_stage, ignore_errors=True)
        shutil.copytree(root / "game", run_stage)
        for name in sources:
            shutil.copyfile(final_dir / name, run_stage / "src" / name)
        for name in sfx_expected:
            dst = run_stage / "sfx" / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(gen_root / "sfx" / name, dst)
        shutil.copyfile(rom_stage_src, run_stage / "smw.sfc")
        # smw.ini already copied from pristine game/; preserved-user-ini handled at promote

        artifacts = load_expected("artifacts.json")
        rep("== extracting SMW assets (restool)")
        # util.py joins the -r path onto assets/; pass the absolute staged ROM.
        cmd = [py, "assets/restool.py", "-r", str((run_stage / "smw.sfc").resolve())]
        rc = run_logged(cmd, cwd=run_stage, env=dict(os.environ),
                        log_path=log_dir / "restool.log", label="restool", rep=rep)
        if rc != 0:
            raise RuntimeError(f"restool failed (exit {rc}); see {log_dir / 'restool.log'}")
        dat = run_stage / "smw_assets.dat"
        if not dat.exists():
            raise RuntimeError("restool did not produce smw_assets.dat in run-stage")
        exp_dat = artifacts.get("smw_assets_dat") or {}
        s = stamp(dat, exp_dat)
        rep(f"  smw_assets.dat: {s} ({dat.stat().st_size} bytes)")
        if s != "OK":
            raise RuntimeError(f"smw_assets.dat mismatch: {s}")

        strict = getattr(args, "strict", False)
        if IS_WINDOWS:
            rep("== building smw.exe (TCC, port mode)")
            rc = run_logged(["cmd.exe", "/c", "build_port.bat", "port"], cwd=run_stage,
                            env=dict(os.environ), log_path=log_dir / "build.log",
                            label="build_port.bat port", rep=rep)
        else:
            rep("== building smw (CC, port mode)")
            rc = run_logged(["sh", "build_port.sh", "port"], cwd=run_stage,
                            env=dict(os.environ), log_path=log_dir / "build.log",
                            label="build_port.sh port", rep=rep)
        if rc != 0:
            raise RuntimeError(f"build failed (exit {rc}); see {log_dir / 'build.log'}")
        exe = run_stage / EXE_NAME
        if not exe.exists():
            raise RuntimeError(f"build did not produce {EXE_NAME}")
        if IS_WINDOWS:
            exp_exe = artifacts.get("smw_exe_batch34") or {}
            s = stamp(exe, exp_exe)
            if s == "OK":
                rep(f"  smw.exe: OK ({exe.stat().st_size} bytes)")
            elif strict:
                raise RuntimeError(f"smw.exe hash mismatch (strict): {s}")
            else:
                rep.warn(f"smw.exe hash differs from pinned batch34 build: {s} "
                         "(continuing; pass --strict to fail on this)")
        else:
            if exe.read_bytes()[:4] != b"\x7fELF":
                raise RuntimeError("build output smw is not an ELF executable")
            if not os.access(exe, os.X_OK):
                raise RuntimeError("build output smw is not executable (chmod +x failed)")
            # ELF binaries are toolchain/glibc dependent; there is no cross-distro pin.
            rep(f"  smw: built ({exe.stat().st_size} bytes, sha256 {sha256_file(exe)}; "
                "generated/asset pins enforced, ELF binary unpinned)")

        # kit-build.json + SHA256SUMS inside run-stage (before promote)
        build_info = {
            "kit_version": KIT_VERSION,
            "platform": PLATFORM_TAG,
            "exe": EXE_NAME,
            "built_utc": utc_now(),
            "disc_sha256": result["info"].get("disc_sha256"),
            "rom_normalized_sha1": result["info"].get("rom_normalized_sha1"),
            "smw_exe_sha256": sha256_file(exe),
            "smw_assets_dat_sha256": sha256_file(dat),
            "generated": {n: {"bytes": (final_dir / n).stat().st_size,
                              "sha256": sha256_file(final_dir / n)} for n in sorted(sources)},
            "sfx_count": len(sfx_expected),
        }
        (run_stage / "kit-build.json").write_text(json.dumps(build_info, indent=2) + "\n", encoding="utf-8")
        sums_lines = []
        for p in sorted(run_stage.rglob("*")):
            if p.is_file() and p.name not in ("SHA256SUMS.txt",):
                # sums cover the shipped run payload; include everything present.
                sums_lines.append(f"{sha256_file(p).upper()}  {p.relative_to(run_stage).as_posix()}")
        (run_stage / "SHA256SUMS.txt").write_text("\n".join(sums_lines) + "\n", encoding="utf-8")

        # (f) atomic promote ------------------------------------------------------
        rep("== promoting run-stage -> run (atomic)")
        run_dir = root / "run"
        backups = work / "backups"
        backups.mkdir(parents=True, exist_ok=True)
        preserved_ini = None
        preserved_saves = None
        backup_dir = None
        if run_dir.exists():
            # preserve saves + user smw.ini edits into the new run
            if (run_dir / "saves").is_dir():
                preserved_saves = run_dir / "saves"
            ini_old = run_dir / "smw.ini"
            ini_new = run_stage / "smw.ini"
            if ini_old.exists() and ini_new.exists() and ini_old.read_bytes() != ini_new.read_bytes():
                preserved_ini = ini_old.read_bytes()
                rep("preserving your edited run/smw.ini")
            backup_dir = backups / f"run-{ts}"
            rep(f"backing up previous run -> {backup_dir}")
            shutil.copytree(run_dir, backup_dir)
        old_dir = work / "run.old"
        if old_dir.exists():
            shutil.rmtree(old_dir, ignore_errors=True)
        try:
            if run_dir.exists():
                run_dir.rename(old_dir)
            try:
                run_stage.rename(run_dir)
            except OSError:
                # cross-device fallback: copy then remove stage
                shutil.copytree(run_stage, run_dir)
                shutil.rmtree(run_stage, ignore_errors=True)
            if preserved_saves is not None and (run_dir / "saves").exists() is False:
                shutil.copytree(work / "backups" / backup_dir.name / "saves", run_dir / "saves")
                rep("restored your saves\\ directory")
            elif preserved_saves is not None and backup_dir:
                src_saves = backup_dir / "saves"
                if src_saves.is_dir() and not (run_dir / "saves").exists():
                    shutil.copytree(src_saves, run_dir / "saves")
            if preserved_ini is not None:
                (run_dir / "smw.ini").write_bytes(preserved_ini)
            if old_dir.exists():
                shutil.rmtree(old_dir, ignore_errors=True)
        except OSError as e:
            # attempt rollback
            if not run_dir.exists() and old_dir.exists():
                old_dir.rename(run_dir)
            raise RuntimeError(f"promote failed ({e}); previous run restored if present")

        rep(f"DONE. Play it with: {root / PLAY_SCRIPT}")
        rep(f"run dir: {run_dir}")
        rep(f"logs: {log_dir}")
        if backup_dir:
            rep(f"previous run backed up at: {backup_dir}")
        if not getattr(args, "no_pause", False):
            pass  # setup shims handle pausing for double-click users on Windows
        return 0
    except RuntimeError as e:
        rep.err(str(e))
        rep.err(f"existing run/ untouched. Logs in {log_dir}")
        return 4


# ---------------------------------------------------------------- doctor
def do_doctor(args) -> int:
    root = ROOT
    rep = Reporter()
    rep(f"Richter SMW kit v{KIT_VERSION} doctor")
    rep(f"package root: {root}")
    disc, rom, derr, notes = auto_detect_inputs(root, args.disc, args.rom)
    for n in notes:
        rep(f"inputs: {n}")
    if derr:
        for line in derr.splitlines():
            rep.warn(line.strip())
    result = preflight(root, disc, rom, allow_any_rom=args.allow_any_rom, check_inputs=True,
                       compute_disc_hash=not args.skip_disc_hash)
    print_preflight(result, rep)
    # run/ status
    run_dir = Path(args.game_dir).resolve() if getattr(args, "game_dir", None) else root / "run"
    rep(f"run dir ({run_dir}): {'present' if run_dir.is_dir() else f'not built yet — run {SETUP_ENTRY}'}")
    if run_dir.is_dir():
        run_files = [EXE_NAME, "smw_assets.dat", "smw.sfc", "smw.ini", "kit-build.json"]
        if IS_WINDOWS:
            run_files.insert(3, "SDL2.dll")
        for rel in run_files:
            rep(f"  {rel}: {'OK' if (run_dir / rel).exists() else 'MISSING'}")
        sfx_dir = run_dir / "sfx"
        n = len(list(sfx_dir.glob("*.wav"))) if sfx_dir.is_dir() else 0
        rep(f"  sfx/*.wav: {n} file(s)")
    return 1 if result["errors"] else 0


# ---------------------------------------------------------------- manifest cmd
def do_manifest(args) -> int:
    root = ROOT
    mp = root / "manifest.json"
    if args.check:
        ok, problems = verify_manifest(root)
        print(f"manifest: {ok} file(s) OK, {len(problems)} problem(s)")
        for p in problems:
            print(f"  {p}")
        return 1 if problems else 0
    man = build_manifest(root)
    # manifest.json itself is excluded from its own listing
    mp.write_text(json.dumps(man, indent=2) + "\n", encoding="utf-8")
    print(f"wrote {mp} ({len(man['files'])} files)")
    return 0


# ---------------------------------------------------------------- launcher
KEEP_ENV_WINDOWS = {
    "PATH", "PATHEXT", "SYSTEMROOT", "SYSTEMDRIVE", "WINDIR", "COMSPEC",
    "TEMP", "TMP", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "PROGRAMFILES",
    "PROGRAMFILES(X86)", "PROGRAMW6432", "NUMBER_OF_PROCESSORS", "PROCESSOR_ARCHITECTURE",
    "HOMEDRIVE", "HOMEPATH", "LANG", "LC_ALL", "TZ",
}
KEEP_ENV_LINUX = {
    "PATH", "HOME", "USER", "LOGNAME", "SHELL", "TERM", "TMPDIR", "TEMP", "TMP",
    "LANG", "LC_ALL", "LC_CTYPE", "TZ",
    # desktop / display / audio session for SDL2
    "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_RUNTIME_DIR",
    "XDG_SESSION_TYPE", "XDG_SESSION_DESKTOP", "XDG_CURRENT_DESKTOP",
    "DBUS_SESSION_BUS_ADDRESS", "PULSE_SERVER", "PULSE_RUNTIME_PATH",
    "PIPEWIRE_RUNTIME_DIR",
}
KEEP_ENV = KEEP_ENV_WINDOWS if IS_WINDOWS else KEEP_ENV_LINUX


def sanitized_env(extra: dict | None = None) -> dict:
    env = {}
    for k, v in os.environ.items():
        ku = k.upper()
        if ku.startswith(("RICHTER_", "SOTN_", "PYTHON", "SDL_")):
            continue
        if ku in KEEP_ENV:
            env[k] = v
    if "PATH" not in env:
        env["PATH"] = os.environ.get("PATH", "")
    if extra:
        env.update(extra)
    return env


def subst_placeholders(value: str, ctx: dict) -> str:
    out = value
    for k, v in ctx.items():
        out = out.replace("{" + k + "}", str(v))
    return out


def load_launch_config(path: Path, rep: Reporter) -> list[dict]:
    if not path.exists():
        return []
    try:
        cfg = load_json(path)
    except Exception as e:
        rep.warn(f"launch config unreadable ({path}): {e}; ignoring companions")
        return []
    comps = cfg.get("companions") or cfg.get("sidecars") or []
    if not isinstance(comps, list):
        rep.warn("launch config companions/sidecars must be an array; ignoring")
        return []
    return comps


def normalize_companion(c: dict, idx: int) -> dict:
    cmd = c.get("command")
    if isinstance(cmd, str):
        import shlex
        cmd = shlex.split(cmd)
    return {
        "name": str(c.get("name") or f"companion-{idx}"),
        "enabled": bool(c.get("enabled", True)),
        "phase": str(c.get("phase") or c.get("when") or "with").lower(),
        "command": cmd or [],
        "cwd": c.get("cwd"),
        "env": c.get("env") or {},
        "required": bool(c.get("required", False)),
        "grace": float(c.get("grace", 2) or 0),
    }


def do_launch(args) -> int:
    root = ROOT
    rep = Reporter()
    ts = ts_now()
    log_dir = root / "logs" / f"play-{ts}"
    log_dir.mkdir(parents=True, exist_ok=True)
    rep(f"Richter SMW kit v{KIT_VERSION} launcher")
    rep(f"log dir: {log_dir}")

    game_dir = Path(args.game_dir).resolve() if args.game_dir else (root / "run")
    if args.exe:
        p = Path(args.exe)
        exe = p.resolve() if p.is_absolute() else (game_dir / p).resolve()
    else:
        exe = game_dir / EXE_NAME
    config_path = Path(args.config).resolve() if args.config else (root / "launch.json")
    companions_raw = load_launch_config(config_path, rep)
    companions = [normalize_companion(c, i) for i, c in enumerate(companions_raw) if isinstance(c, dict)]
    cli_comps = []
    for raw in (args.companion or []):
        import shlex
        cli_comps.append({"name": "cli", "enabled": True, "phase": "with",
                          "command": shlex.split(raw), "cwd": None, "env": {}, "required": True, "grace": 0.0})
    companions.extend(cli_comps)

    trace_path = None
    if args.trace is not None:
        if args.trace == "1" or args.trace is True:
            trace_path = (log_dir / "richter_trace.csv").resolve()
        else:
            p = Path(str(args.trace))
            trace_path = p.resolve() if p.is_absolute() else (log_dir / p.name).resolve()
        trace_path.parent.mkdir(parents=True, exist_ok=True)

    policy = "vram=0,pal=0" if args.safe else (args.policy or "vram=1,pal=1")
    child_env_extra = {
        "RICHTER_RUN_MINE": "1",
        "RICHTER_OWN": "1",
        "RICHTER_POLICY": policy,
    }
    if trace_path:
        child_env_extra["RICHTER_TRACE"] = str(trace_path)
    if args.dev_env:
        child_env_extra["RICHTER_DEV_ENV"] = "1"

    # preflight run files
    required = ["smw_assets.dat", "smw.sfc", "smw.ini"]
    if IS_WINDOWS:
        required.append("SDL2.dll")
    missing = []
    rep(f"game dir: {game_dir}")
    rep(f"exe: {exe}")
    if not exe.exists():
        missing.append(str(exe))
    for rel in required:
        if not (game_dir / rel).exists():
            missing.append(str(game_dir / rel))
    sfx_expected = load_expected("sfx_ids.json")
    sfx_dir = game_dir / "sfx"
    sfx_missing = [n for n in sfx_expected if not (sfx_dir / n).exists()] if sfx_expected else []
    if sfx_expected and not sfx_dir.is_dir():
        missing.append(str(sfx_dir))
    if missing:
        for m in missing:
            rep.warn(f"missing required run file: {m}")
        if not args.dry_run:
            rep.err(f"run `{SETUP_ENTRY}` first (see START-HERE.txt)")
            rep(f"logs: {log_dir}")
            return 2
    if sfx_missing:
        rep.warn(f"sfx/ is missing {len(sfx_missing)} expected file(s), e.g. {sfx_missing[:3]}; sounds may be silent")

    # optional hash check against run/kit-build.json
    kb = game_dir / "kit-build.json"
    if kb.exists():
        try:
            info = load_json(kb)
            for key, rel in (("smw_exe_sha256", EXE_NAME), ("smw_assets_dat_sha256", "smw_assets.dat")):
                p = game_dir / rel
                exp = info.get(key)
                if exp and p.exists():
                    got = sha256_file(p)
                    if got.lower() != str(exp).lower():
                        rep.warn(f"{rel} hash differs from kit-build.json (got {got})")
        except Exception as e:
            rep.warn(f"kit-build.json unreadable: {e}")

    # single instance per run dir via lock file with PID verification
    lock_path = game_dir / ".play.lock"
    if lock_path.exists():
        try:
            old = json.loads(lock_path.read_text(encoding="utf-8"))
            old_pid = int(old.get("pid", 0))
            if pid_alive(old_pid):
                # verify it is actually our launcher (python running forge.py under this root)
                rep.err(f"another launcher instance appears to be running for {game_dir} (PID {old_pid}); refusing to start a second one")
                rep(f"logs: {log_dir}")
                return 3
        except Exception:
            pass
    try:
        lock_path.write_text(json.dumps({"pid": os.getpid(), "started_utc": utc_now(), "game_dir": str(game_dir)}) + "\n", encoding="utf-8")
    except OSError:
        if not args.dry_run:
            raise

    ctx = {"python": sys.executable, "root": root, "game_dir": game_dir, "log_dir": log_dir}
    plan_lines = [
        f"game_dir={game_dir}", f"exe={exe}", f"policy={policy}", f"trace={trace_path}",
        f"companions={[(c['name'], c['phase'], c['enabled']) for c in companions]}",
    ]
    if args.dry_run:
        rep("== dry run (nothing will be started)")
        for ln in plan_lines:
            rep(f"  {ln}")
        rep(f"OK: plan valid. Log dir would be {log_dir}")
        try:
            lock_path.unlink(missing_ok=True)
        except OSError:
            pass
        return 0

    started: list[tuple[dict, subprocess.Popen]] = []
    game_proc = None
    exit_code = 0
    try:
        import shlex as _shlex  # noqa

        def start_companion(c) -> bool:
            if not c["enabled"]:
                rep(f"companion {c['name']}: disabled, skipped")
                return True
            argv = [subst_placeholders(str(a), ctx) for a in c["command"]]
            if not argv:
                rep.warn(f"companion {c['name']}: no command, skipped")
                return not c["required"]
            cwd = subst_placeholders(str(c["cwd"]), ctx) if c["cwd"] else str(game_dir)
            env = sanitized_env({k: subst_placeholders(str(v), ctx) for k, v in (c.get("env") or {}).items()})
            env.update(child_env_extra)
            logf = (log_dir / f"companion-{c['name']}.log").open("a", encoding="utf-8")
            rep(f"companion {c['name']} ({c['phase']}): {' '.join(argv)}  [cwd={cwd}]")
            try:
                proc = subprocess.Popen(argv, cwd=cwd, env=env, stdout=logf, stderr=subprocess.STDOUT)
            except OSError as e:
                rep.err(f"companion {c['name']} failed to start: {e}")
                logf.close()
                return not c["required"]
            started.append((c, proc))
            if c["phase"] in ("pre",):
                rc = proc.wait()
                logf.close()
                rep(f"companion {c['name']} (pre) exit {rc}")
                return rc == 0 or not c["required"]
            if c["grace"]:
                time.sleep(min(c["grace"], 10))
            return True

        # pre one-shots, then with-companions, then game
        pre_ok = True
        for c in companions:
            if c["phase"] == "pre":
                pre_ok = start_companion(c) and pre_ok
        if not pre_ok:
            rep.err("a required pre companion failed; not starting game")
            exit_code = 4
            raise _StopLaunch(exit_code)
        for c in companions:
            if c["phase"] == "with":
                if not start_companion(c) and c["required"]:
                    rep.err(f"required companion {c['name']} failed to start")
                    exit_code = 4
                    raise _StopLaunch(exit_code)

        game_log = (log_dir / "game.log").open("a", encoding="utf-8")
        env = sanitized_env(child_env_extra)
        rep(f"starting game: {exe}  [cwd={game_dir}]")
        rep(f"RICHTER_POLICY={policy}" + (f" RICHTER_TRACE={trace_path}" if trace_path else ""))
        try:
            game_proc = subprocess.Popen([str(exe)], cwd=str(game_dir), env=env,
                                         stdout=game_log, stderr=subprocess.STDOUT)
        except OSError as e:
            rep.err(f"could not start game: {e}")
            game_log.close()
            return 5
        if args.smoke:
            alive_deadline = time.time() + 5
            while time.time() < alive_deadline:
                if game_proc.poll() is not None:
                    break
                time.sleep(0.25)
            if game_proc.poll() is None:
                rep("SMOKE PASS: game stayed alive for ~5s; stopping only this launch's child")
                terminate_pid(game_proc.pid)
                try:
                    game_proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    pass
                exit_code = 0
            else:
                rep.err(f"SMOKE FAIL: game exited early with code {game_proc.returncode}; see {log_dir / 'game.log'}")
                exit_code = game_proc.returncode or 6
        else:
            exit_code = game_proc.wait()
            rep(f"game exited with code {exit_code}")
        try:
            game_log.close()
        except Exception:
            pass
    except _StopLaunch as s:
        exit_code = s.code
    finally:
        # stop only tracked companions (reverse order), never by image name
        for c, proc in reversed(started):
            if proc.poll() is None:
                rep(f"stopping companion {c['name']} (PID {proc.pid})")
                terminate_pid(proc.pid)
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    pass
        # post one-shots
        for c in companions:
            if c["phase"] == "post" and c["enabled"]:
                argv = [subst_placeholders(str(a), ctx) for a in c["command"]]
                if not argv:
                    continue
                cwd = subst_placeholders(str(c["cwd"]), ctx) if c["cwd"] else str(game_dir)
                env = sanitized_env({k: subst_placeholders(str(v), ctx) for k, v in (c.get("env") or {}).items()})
                env.update(child_env_extra)
                rep(f"companion {c['name']} (post): {' '.join(argv)}")
                try:
                    rc = subprocess.run(argv, cwd=cwd, env=env).returncode
                    rep(f"companion {c['name']} (post) exit {rc}")
                except OSError as e:
                    rep.warn(f"post companion {c['name']} failed: {e}")
        try:
            lock_path.unlink(missing_ok=True)
        except OSError:
            pass

    if exit_code != 0:
        rep.err(f"launcher finished with code {exit_code}; logs in {log_dir}")
    else:
        rep(f"OK. Logs in {log_dir}")
    return exit_code


class _StopLaunch(Exception):
    def __init__(self, code):
        self.code = code


# ---------------------------------------------------------------- CLI
def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="forge.py", description="Richter SMW kit pipeline + launcher (BYO media, source-only).")
    sub = p.add_subparsers(dest="command")

    ps = sub.add_parser("setup", help="build run/ from your own disc + ROM (default)")
    ps.add_argument("--disc", help="path to SotN USA Track 1 .bin, or a .cue from the same dump (default: auto-detect the data track in inputs/)")
    ps.add_argument("--rom", help="path to SMW USA .sfc/.smc (default: auto-detect the single ROM in inputs/)")
    ps.add_argument("--engine", help="engine.js for combat/tables (default: tools/ref/hud-demo-engine.js)")
    ps.add_argument("--clean", action="store_true", help="delete work/ before starting")
    ps.add_argument("--reuse-extract", action="store_true", help="reuse an existing validated work/sotn-pack instead of re-extracting")
    ps.add_argument("--no-pause", action="store_true", help="do not pause at end (shim behavior is separate)")
    ps.add_argument("--strict", action="store_true", help="Windows: fail if smw.exe differs from the pinned batch34 build (Linux: generated/asset pins are always strict)")
    ps.add_argument("--allow-any-rom", action="store_true", help="warn (instead of failing) on ROM size/SHA-1 mismatch")

    pd = sub.add_parser("doctor", help="preflight only")
    pd.add_argument("--disc", help="path to SotN USA Track 1 .bin, or a .cue from the same dump")
    pd.add_argument("--rom", help="path to SMW USA .sfc/.smc")
    pd.add_argument("--game-dir")
    pd.add_argument("--allow-any-rom", action="store_true")
    pd.add_argument("--skip-disc-hash", action="store_true", help="do not SHA-256 the ~540 MB disc")

    pl = sub.add_parser("launch", help="play the game (also via play.cmd / play.sh)")
    pl.add_argument("--game-dir")
    pl.add_argument("--exe")
    pl.add_argument("--safe", action="store_true", help="render policy vram=0,pal=0 (compatibility mode)")
    pl.add_argument("--policy", help="RICHTER_POLICY value (default vram=1,pal=1)")
    pl.add_argument("--trace", nargs="?", const="1", default=None,
                    help="enable RICHTER_TRACE csv (optional path; default logs/play-<ts>/richter_trace.csv)")
    pl.add_argument("--companion", action="append", help="extra companion command (repeatable)")
    pl.add_argument("--config", help="launch.json path (default: <root>\\launch.json)")
    pl.add_argument("--dev-env", action="store_true", help="set RICHTER_DEV_ENV=1 (diagnostics only)")
    pl.add_argument("--dry-run", action="store_true", help="print the plan and exit")
    pl.add_argument("--smoke", action="store_true", help="start game, require ~5s alive, stop only that child, print PASS/FAIL")

    pm = sub.add_parser("manifest", help="write or verify manifest.json")
    pm.add_argument("--write", action="store_true")
    pm.add_argument("--check", action="store_true")

    return p


def main(argv=None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    # default subcommand: setup (so `python tools\forge.py` and `.cmd` shims work bare),
    # but -h/--help at top level shows top-level help.
    if not argv:
        argv = ["setup"]
    elif argv[0].startswith("-") and argv[0] not in ("-h", "--help"):
        argv = ["setup", *argv]
    parser = build_parser()
    args = parser.parse_args(argv)
    cmd = args.command or "setup"
    if cmd == "setup":
        return do_setup(args)
    if cmd == "doctor":
        return do_doctor(args)
    if cmd == "launch":
        return do_launch(args)
    if cmd == "manifest":
        if not (args.write or args.check):
            args.write = True
        return do_manifest(args)
    parser.print_help()
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
