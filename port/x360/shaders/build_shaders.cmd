@echo off
rem draw.hlsl -> draw_vs.h, draw_ps.h (kept, so that the build does not need this step)
if "%RXDK360%"=="" set RXDK360=E:\RXDK-360
set FXC="%RXDK360%\bin\win32\fxc.exe" /nologo
%FXC% /T vs_3_0 /E drawVS /Vn g_vs /Fh "%~dp0draw_vs.h" "%~dp0draw.hlsl" || exit /b 1
%FXC% /T ps_3_0 /E drawPS /Vn g_ps /Fh "%~dp0draw_ps.h" "%~dp0draw.hlsl" || exit /b 1
echo OK
