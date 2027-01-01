@echo off
REM doctor.cmd - preflight only: versions, hashes, missing files (see docs\TROUBLESHOOTING.md)
setlocal
set "ROOT=%~dp0"
where py >nul 2>&1
if not errorlevel 1 goto use_py
where python >nul 2>&1
if not errorlevel 1 goto use_python
echo ERROR: Python 3.11+ not found. Install Python from https://www.python.org/downloads/
echo then run:  py -m pip install -r "%ROOT%requirements.txt"
exit /b 127

:use_py
py -3 "%ROOT%tools\forge.py" doctor %*
exit /b %errorlevel%

:use_python
python "%ROOT%tools\forge.py" doctor %*
exit /b %errorlevel%
