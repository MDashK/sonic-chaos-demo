@echo off
rem PC build that verifies every guest memory access (bugs of the game itself end up in log.txt)
setlocal
if "%VSDIR%"=="" set "VSDIR=E:\Microsoft Visual Studio\2022\Professional"
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
if not exist win\out\chk mkdir win\out\chk
if not exist win\out\defs\SDL2.lib (
  python -W ignore tools\mkdefs.py .. win\out\defs || exit /b 1
  for %%d in (SDL2 SDL2_image SDL2_mixer SDL2_real) do lib /nologo /machine:x86 /def:win\out\defs\%%d.def /out:win\out\defs\%%d.lib >nul || exit /b 1
)
cl /nologo /MP /O1 /Oy- /DCHECK /arch:SSE2 /fp:precise /MT /W0 /Zi /Isrc /Igen /Fowin\out\chk\ /Fdwin\out\chk\ /Fewin\out\check.exe gen\*.c src\rt.c src\native.c src\host.c src\batch.c src\harness.c win\out\defs\SDL2.lib win\out\defs\SDL2_image.lib win\out\defs\SDL2_mixer.lib /link /debug /largeaddressaware:no > win\out\check.log || (findstr /i "error" win\out\check.log & exit /b 1)
echo OK
