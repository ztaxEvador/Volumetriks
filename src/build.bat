@echo off
rem Construit volumetriks.asi. A lancer depuis une invite "x64 Native Tools" de Visual Studio.
rem VISE_SDK = dossier include du SDK VISE. "build.bat test" construit aussi les deux bancs d'essai.
setlocal
if not defined VCINSTALLDIR (echo Lance depuis une invite "x64 Native Tools" de Visual Studio & exit /b 1)
cd /d "%~dp0"
if not defined VISE_SDK set "VISE_SDK=%~dp0..\..\VISE-Offline-Luau-0.1.0-windows-x64\include"
if not exist "%VISE_SDK%\vise.hpp" (echo Definis VISE_SDK = dossier include du SDK VISE & exit /b 1)
if not exist out\mh mkdir out\mh
rem --- programmes graphiques (dxc vient du Windows SDK)
set PROG=Noise Chou Ambient Debut Advect Curl Confine Diverge Clear1 Rouge Noir Project Predict Transport OccFine Light BoomCS NukeCS FeuCS Compose ComposeOut
set PNEU=Advect Curl Confine Diverge Clear1 Rouge Noir Project Predict Transport TrailStep OccTrail OccFine Noise Light Ambient MarchCS Compose ComposeOut
set VAPE=Bruit Mesure Recale Transport Rotationnel Forces Diverge Rouge Noir Vide Projette Lisse Compose ComposeOut
del /q out\*.fini out\*.err 2>nul
(for %%E in (%PROG%) do @echo #include "out/%%E.h") > shaders.h
(for %%E in (%PNEU%) do @echo #include "out/p_%%E.h") > shaders_pneus.h
(for %%E in (%VAPE%) do @echo #include "out/v_%%E.h") > shaders_vapeur.h
for %%E in (%PROG%) do start "" /b cmd /c "(dxc -nologo -T cs_6_0 -O3 -E %%E -Fh out\%%E.h -Vn g_%%E boom.hlsl || echo echec %%E>out\%%E.err) & echo x>out\%%E.fini"
for %%E in (%PNEU%) do start "" /b cmd /c "(dxc -nologo -T cs_6_0 -O3 -E %%E -Fh out\p_%%E.h -Vn gp_%%E pneus.hlsl || echo echec %%E>out\p_%%E.err) & echo x>out\p_%%E.fini"
for %%E in (%VAPE%) do start "" /b cmd /c "(dxc -nologo -T cs_6_0 -O3 -E %%E -Fh out\v_%%E.h -Vn gv_%%E vapeur.hlsl || echo echec %%E>out\v_%%E.err) & echo x>out\v_%%E.fini"
:attente
for %%E in (%PROG%) do if not exist out\%%E.fini (ping -n 2 127.0.0.1 >nul & goto attente)
for %%E in (%PNEU%) do if not exist out\p_%%E.fini (ping -n 2 127.0.0.1 >nul & goto attente)
for %%E in (%VAPE%) do if not exist out\v_%%E.fini (ping -n 2 127.0.0.1 >nul & goto attente)
if exist out\*.err exit /b 1
rem double precision : refusee par certaines cartes (souvent un nombre sans f dans un ?:)
findstr /m /c:"Double-precision" out\*.h && (echo echec : double precision dans ces programmes & exit /b 1)
set CF=/nologo /std:c++20 /O2 /EHa /MT /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I "%VISE_SDK%"
cl /nologo /c /O2 /MT /Foout\mh\ minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c || exit /b 1
cl %CF% /LD /Foout\module.obj /Feout\volumetriks.asi module.cpp out\mh\*.obj dxguid.lib user32.lib gdi32.lib ole32.lib mfplat.lib mfreadwrite.lib mfuuid.lib xaudio2.lib || exit /b 1
if not exist ..\dist mkdir ..\dist
copy /y out\volumetriks.asi ..\dist\ >nul
if /i not "%1"=="test" (echo OK : dist\volumetriks.asi & exit /b 0)
cl %CF% /Foout\essai_rendu.obj /Feout\essai_rendu.exe essai_rendu.cpp d3d12.lib dxgi.lib dxguid.lib || exit /b 1
cl %CF% /Foout\essai_fluidite.obj /Feout\essai_fluidite.exe essai_fluidite.cpp d3d12.lib dxgi.lib dxguid.lib || exit /b 1
cl %CF% /Foout\essai_pneus.obj /Feout\essai_pneus.exe essai_pneus.cpp d3d12.lib dxgi.lib dxguid.lib || exit /b 1
cl %CF% /Foout\essai_vapeur.obj /Feout\essai_vapeur.exe essai_vapeur.cpp d3d12.lib dxgi.lib dxguid.lib || exit /b 1
cl %CF% /Foout\essai_dlss.obj /Feout\essai_dlss.exe essai_dlss.cpp out\mh\*.obj d3d12.lib dxgi.lib dxguid.lib user32.lib || exit /b 1
cl %CF% /Foout\essai_hote.obj /Feout\essai_hote.exe essai_hote.cpp user32.lib || exit /b 1
echo OK : dist\volumetriks.asi et bancs d'essai
