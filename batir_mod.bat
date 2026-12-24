@echo off
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
if not exist build\mods\vr_quest\coeur mkdir build\mods\vr_quest\coeur
if not exist mod\coeur mkdir mod\coeur
cl /nologo /c /MP6 /O2 /MT /EHa /std:c++17 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /DNOMINMAX /W3 vr_quest.cpp socle.cpp verif_vr.cpp verif_socle.cpp verif_image.cpp verif_relief.cpp verif_manettes.cpp /Fobuild\ || exit /b 1
link /nologo /DLL build\vr_quest.obj /OUT:build\vr_coeur.dll || exit /b 1
link /nologo /DLL build\socle.obj /OUT:build\vr_quest.dll || exit /b 1
for %%f in (verif_vr verif_socle verif_image verif_relief verif_manettes) do link /nologo build\%%f.obj /OUT:build\%%f.exe || exit /b 1
copy /y build\vr_coeur.dll build\mods\vr_quest\coeur\ >nul
powershell -NoProfile -Command "$p='verif_vr rien','verif_vr douceur','verif_socle rien','verif_image rien','verif_relief rien','verif_manettes rien' | %%{ $e,$g=$_ -split ' '; $o=if($g -eq 'rien'){$e}else{$g}; $h=@{}; if($g -ne 'rien'){$h.ArgumentList=$g}; $x=Start-Process build\$e.exe @h -NoNewWindow -PassThru -RedirectStandardOutput build\$o.txt; $null=$x.Handle; $x }; $n=0; foreach($x in $p){ if(-not $x.WaitForExit(70000)){ $x.Kill(); 'TROP LONG' ; $n=1 } elseif($x.ExitCode){ $n=1 } }; Get-Content build\verif_vr.txt,build\douceur.txt,build\verif_socle.txt,build\verif_image.txt,build\verif_relief.txt,build\verif_manettes.txt; exit $n" || exit /b 1
copy /y build\vr_coeur.dll mod\coeur\ >nul
rem la base ne change presque jamais : ne la remplacer que si son code a change
fc /b socle.cpp build\socle.fait >nul 2>nul && fc /b coeur.h build\coeur.fait >nul 2>nul && if exist mod\vr_quest.dll goto fini
copy /y build\vr_quest.dll mod\ >nul
copy /y socle.cpp build\socle.fait >nul
copy /y coeur.h build\coeur.fait >nul
:fini
echo MOD PRET
