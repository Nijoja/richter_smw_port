@echo off
REM doctor.cmd - preflight only: versions, hashes, missing files (see docs\TROUBLESHOOTING.md)
setlocal
set ROOT=%~dp0
where py >nul 2>&1
if not errorlevel 1 (
  py -3 "%ROOT%tools\forge.py" doctor %*
  exit /b %errorlevel%
)
where python >nul 2>&1
if not errorlevel 1 (
  python "%ROOT%tools\forge.py" doctor %*
  exit /b %errorlevel%
)
echo ERROR: Python 3.11+ not found. Install Python from https://www.python.org/downloads/
echo then run:  py -m pip install -r "%ROOT%requirements.txt"
exit /b 127
