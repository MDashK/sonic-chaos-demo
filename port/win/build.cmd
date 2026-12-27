@echo off
rem PC build (x86) used to check the port against the original exe: win\out\sonicchaos.exe, win\out\proxy\SDL2.dll
setlocal
if "%VSDIR%"=="" set "VSDIR=E:\Microsoft Visual Studio\2022\Professional"
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0.."
if not exist win\out\obj mkdir win\out\obj
if not exist win\out\proxy mkdir win\out\proxy
if not exist win\out\defs\SDL2.lib (
  python -W ignore tools\mkdefs.py .. win\out\defs || exit /b 1
  for %%d in (SDL2 SDL2_image SDL2_mixer SDL2_real) do lib /nologo /machine:x86 /def:win\out\defs\%%d.def /out:win\out\defs\%%d.lib >nul || exit /b 1
)
cl /nologo /MP /O2 /arch:SSE2 /fp:precise /MT /W0 /Zi /Isrc /Igen /Fowin\out\obj\ /Fdwin\out\obj\ /Fewin\out\sonicchaos.exe gen\*.c src\rt.c src\native.c src\host.c src\batch.c src\harness.c win\out\defs\SDL2.lib win\out\defs\SDL2_image.lib win\out\defs\SDL2_mixer.lib /link /debug /largeaddressaware:no > win\out\build.log || (findstr /i "error" win\out\build.log & exit /b 1)
cl /nologo /O2 /MT /W0 /LD /Fowin\out\proxy\ /Fewin\out\proxy\SDL2.dll win\proxy.c src\harness.c win\out\defs\SDL2_real.lib /link /def:win\out\defs\proxy.def >> win\out\build.log || (findstr /i "error" win\out\build.log & exit /b 1)
echo OK
