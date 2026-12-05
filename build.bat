@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem Shimai Engine desktop build (MSVC, Visual Studio 2022 Build Tools):
rem   build\shimai.exe (the player, needs SDL2: tools\get_sdl2.bat), shtool, shcon, shrender,
rem   shmusic (the music needs ymfm: tools\get_ymfm.bat, and Nuked-SC55: tools\get_nukedsc55.bat,
rem   and minimp3: tools\get_minimp3.bat)
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not exist build\obj mkdir build\obj
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set CFLAGS=/nologo /O2 /W4 /wd4996 /Isrc\core
set CORE=src\core\sh_gra.c src\core\sh_script.c src\core\sh_vm.c src\core\sh_petals.c src\core\sh_compose.c src\core\sh_front.c src\core\sh_x86.c src\core\sh_pmd.c src\core\sh_nax.c src\core\sh_clean.c src\core\sh_fix.c
set HOST=src\host\sh_files.c src\host\sh_tidy.c
cl %CFLAGS% /Fobuild\obj\ /Febuild\shtool.exe src\tools\shtool.c %CORE% src\host\sh_tidy.c || exit /b 1
cl %CFLAGS% /Fobuild\obj\ /Febuild\shcon.exe src\tools\shcon.c %CORE% || exit /b 1
cl %CFLAGS% /Fobuild\obj\ /Febuild\shrender.exe src\tools\shrender.c %CORE% %HOST% || exit /b 1
if not exist third_party\ymfm\src\ymfm_opl.h (echo ymfm missing: run tools\get_ymfm.bat & exit /b 1)
set OPL=build\obj\sh_opl.obj build\obj\sh_opn.obj build\obj\ymfm_opl.obj build\obj\ymfm_opn.obj ^
   build\obj\ymfm_adpcm.obj build\obj\ymfm_misc.obj build\obj\ymfm_pcm.obj build\obj\ymfm_ssg.obj
cl /nologo /O2 /W3 /EHsc /std:c++14 /c /Isrc\core /Ithird_party\ymfm\src /Fobuild\obj\ src\host\sh_opl.cpp ^
   src\host\sh_opn.cpp third_party\ymfm\src\ymfm_opl.cpp third_party\ymfm\src\ymfm_opn.cpp ^
   third_party\ymfm\src\ymfm_adpcm.cpp third_party\ymfm\src\ymfm_misc.cpp ^
   third_party\ymfm\src\ymfm_pcm.cpp third_party\ymfm\src\ymfm_ssg.cpp || exit /b 1
rem Nuked-SC55's emulator (C++23), built once into build\obj\nsc; sh_gs.cpp every time
if not exist third_party\nukedsc55\src\backend\emu.h (echo Nuked-SC55 missing: run tools\get_nukedsc55.bat & exit /b 1)
set NSC=third_party\nukedsc55\src\backend
set NSCFLAGS=/nologo /O2 /EHsc /std:c++latest /c /Isrc\host\nukedsc55 /I%NSC% /Fobuild\obj\nsc\
if not exist build\obj\nsc mkdir build\obj\nsc
if not exist build\obj\nsc\emu.obj (
  cl %NSCFLAGS% %NSC%\*.cpp %NSC%\decoder2\*.cpp || exit /b 1
  cl /nologo /O2 /c /Fobuild\obj\nsc\ %NSC%\sha\sha224-256.c || exit /b 1
)
cl %NSCFLAGS% /Isrc\core src\host\sh_gs.cpp || exit /b 1
set GS=build\obj\nsc\*.obj
rem minimp3 (CC0), the CD mode's MP3 decoder, built into sh_mp3.obj
if not exist third_party\minimp3\minimp3_ex.h (echo minimp3 missing: run tools\get_minimp3.bat & exit /b 1)
cl /nologo /O2 /W3 /wd4267 /c /Isrc\core /Ithird_party\minimp3 /Fobuild\obj\ src\host\sh_mp3.c || exit /b 1
set MUSIC=src\host\sh_music.c src\host\sh_smf.c build\obj\sh_mp3.obj %OPL% %GS%
cl %CFLAGS% /Isrc\host /Fobuild\obj\ /Febuild\shmusic.exe src\tools\shmusic.c %CORE% %MUSIC% || exit /b 1
if not exist third_party\SDL2\include\SDL.h (echo SDL2 missing: run tools\get_sdl2.bat & exit /b 1)
rc /nologo /fo build\obj\shimai.res src\host\sdl\shimai.rc || exit /b 1
cl %CFLAGS% /Isrc\host /Ithird_party\SDL2\include /Fobuild\obj\ /Febuild\shimai.exe src\host\sdl\shimai.c ^
   src\host\sdl\shimai_list.c src\host\sdl\shimai_logo.c %CORE% %HOST% %MUSIC% build\obj\shimai.res ^
   /link /LIBPATH:third_party\SDL2\lib\x64 SDL2.lib SDL2main.lib shell32.lib ole32.lib uuid.lib /SUBSYSTEM:WINDOWS || exit /b 1
copy /y third_party\SDL2\lib\x64\SDL2.dll build\ >nul
copy /y third_party\pmdibm\PMDIBM.COM build\ >nul
copy /y third_party\jast\JAST.FNT build\ >nul
copy /y MANUAL.txt build\ >nul
if not exist build\Logo mkdir build\Logo
copy /y third_party\jast\logo\*.* build\Logo\ >nul
if not exist build\Games mkdir build\Games
if not exist build\ROMs\SC-55mk2 mkdir build\ROMs\SC-55mk2
if not exist build\ROMs\YM2608 mkdir build\ROMs\YM2608
copy /y src\host\ROMs-README.txt build\ROMs\README.txt >nul
if not exist build\NAX mkdir build\NAX
copy /y third_party\nax\NAX406.COM build\NAX\ >nul
copy /y third_party\nax\NAX626.COM build\NAX\ >nul
echo Built: build\shimai.exe build\shtool.exe build\shcon.exe build\shrender.exe build\shmusic.exe
