@echo off
REM setup.cmd - build run\ from your own media in inputs\ (see START-HERE.txt)
REM Usage: setup.cmd [--disc PATH] [--rom PATH] [--clean] [--reuse-extract] [--strict]
setlocal
set "ROOT=%~dp0"
where py >nul 2>&1
if not errorlevel 1 goto use_py
where python >nul 2>&1
if not errorlevel 1 goto use_python
echo ERROR: Python 3.11+ not found. Install Python from https://www.python.org/downloads/
echo then run:  py -m pip install -r "%ROOT%requirements.txt"
echo (make sure "Add python.exe to PATH" was checked during install)
exit /b 127

:use_py
py -3 "%ROOT%tools\forge.py" setup %*
exit /b %errorlevel%

:use_python
python "%ROOT%tools\forge.py" setup %*
exit /b %errorlevel%
