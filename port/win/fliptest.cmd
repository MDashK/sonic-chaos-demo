@echo off
if "%VSDIR%"=="" set "VSDIR=E:\Microsoft Visual Studio\2022\Professional"
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0.."
cl /nologo /MT /W0 /Fowin\out\ /Fewin\out\fliptest.exe win\fliptest.c win\out\defs\SDL2.lib win\out\defs\SDL2_image.lib
