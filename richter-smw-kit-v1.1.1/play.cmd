@echo off
REM play.cmd - launch run\smw.exe (double-click entry point; see docs\LAUNCHER.md)
REM Usage: play.cmd [--safe] [--trace] [--policy VALUES]  (all args pass through)
setlocal
set ROOT=%~dp0
where py >nul 2>&1
if not errorlevel 1 (
  py -3 "%ROOT%tools\forge.py" launch %*
  exit /b %errorlevel%
)
where python >nul 2>&1
if not errorlevel 1 (
  python "%ROOT%tools\forge.py" launch %*
  exit /b %errorlevel%
)
echo ERROR: Python 3.11+ not found. Install Python from https://www.python.org/downloads/
echo then run setup.cmd once, then play.cmd again.
exit /b 127
