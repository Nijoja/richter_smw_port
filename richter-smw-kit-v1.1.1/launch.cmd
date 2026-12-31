@echo off
REM launch.cmd - alias of play.cmd (generic launcher entry point)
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
exit /b 127
