@echo off
REM build_port.bat - port-only TCC build for this kit (always -DRICHTER_PORT=1).
REM
REM   build_port.bat port     the only supported mode (argument is accepted
REM                           for compatibility with the setup pipeline)
REM
REM There is no vanilla build in this kit. Run this from the game directory
REM (setup runs it inside work\run-stage, then promotes the result to run\).
setlocal
set SDL2=third_party\SDL2-2.28.1

if not exist "third_party\tcc\tcc.exe" (
  echo ERROR: third_party\tcc\tcc.exe missing - the bundled TCC toolchain is incomplete.
  echo Re-extract the kit zip, or check your antivirus did not quarantine tcc.exe.
  exit /b 1
)
if not exist "%SDL2%\lib\x64\SDL2.dll" (
  echo ERROR: SDL2 runtime missing at %SDL2%\lib\x64\SDL2.dll - re-extract the kit zip.
  exit /b 1
)
if not exist "%SDL2%\include\SDL.h" (
  echo ERROR: SDL2 headers missing at %SDL2%\include\SDL.h - re-extract the kit zip.
  exit /b 1
)
if not exist "src\richter_atlas.c" (
  echo ERROR: generated file src\richter_atlas.c missing.
  echo Run setup.cmd from the kit root first - it generates all 16 files from your own media.
  exit /b 1
)
if not exist "src\rich_gc_beam_art.c" (
  echo ERROR: generated file src\rich_gc_beam_art.c missing.
  echo Run setup.cmd from the kit root first - it generates all 16 files from your own media.
  exit /b 1
)

echo Building Richter port with TCC (-DRICHTER_PORT=1)...
third_party\tcc\tcc.exe -osmw.exe -DRICHTER_PORT=1 -DCOMPILER_TCC=1 -DSTBI_NO_SIMD=1 -DHAVE_STDINT_H=1 -D_HAVE_STDINT_H=1 -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -I%SDL2%/include -L%SDL2%/lib/x64 -lSDL2 -I. src/*.c src/snes/*.c third_party/gl_core/gl_core_3_1.c smb1/*.c smbll/*.c
if errorlevel 1 (
  echo BUILD FAILED
  exit /b 1
)

copy /y %SDL2%\lib\x64\SDL2.dll . >nul
if errorlevel 1 (
  echo ERROR: could not copy SDL2.dll next to smw.exe
  exit /b 1
)
if not exist smw.sfc (
  echo NOTE: smw.sfc not found - copy your own unheadered ROM here to run.
)
echo OK: smw.exe + SDL2.dll
endlocal
exit /b 0
