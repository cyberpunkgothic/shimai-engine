@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem The ARM block's code as a 32-bit Windows DLL for the Palm OS Simulator (x86), which runs
rem PceNativeCall("sharm.dll\0sharmEntry", ...) instead of ARM code: build\palm\sharm.dll,
rem copied beside every simulator in PalmDev\simulators (TX, LifeDrive, ...).  MSVC (VS 2022
rem Build Tools), as the desktop build.  SIM_EXTRA: more flags (e.g. /DSHIMAI_TIMING).
setlocal
cd /d "%~dp0..\.."
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
if not exist build\palm\dll mkdir build\palm\dll
rem (libmad with its portable 64-bit arithmetic in place of the handheld's ARM code)
cl /nologo /O2 /W3 /wd4996 /EHsc /std:c++14 /LD /DSHARM_DLL /Isrc\core /Isrc\host /Isrc\palm\arm ^
   /DFPM_64BIT /DHAVE_CONFIG_H /Isrc\palm\arm\mad /Ithird_party\libmad %SIM_EXTRA% ^
   /Ithird_party\ymfm\src src\palm\arm\sharm.c src\palm\arm\shplay.c src\palm\arm\shmem.c ^
   src\palm\arm\shmusic.c src\palm\arm\shcd.c third_party\libmad\bit.c third_party\libmad\fixed.c ^
   third_party\libmad\frame.c third_party\libmad\huffman.c third_party\libmad\layer12.c ^
   third_party\libmad\layer3.c third_party\libmad\stream.c third_party\libmad\synth.c ^
   third_party\libmad\timer.c src\host\sh_opl.cpp third_party\ymfm\src\ymfm_opl.cpp ^
   third_party\ymfm\src\ymfm_adpcm.cpp third_party\ymfm\src\ymfm_pcm.cpp ^
   src\core\sh_gra.c src\core\sh_script.c src\core\sh_vm.c src\core\sh_petals.c ^
   src\core\sh_compose.c src\core\sh_front.c src\core\sh_x86.c src\core\sh_pmd.c src\core\sh_clean.c src\core\sh_fix.c ^
   /Fobuild\palm\dll\ /Febuild\palm\sharm.dll > build\palm\sharm_dll.log 2>&1
if errorlevel 1 (type build\palm\sharm_dll.log & exit /b 1)
for /d %%D in ("%LOCALAPPDATA%\Programs\PalmDev\simulators\*") do (
  if exist "%%D\PalmSim.exe" copy /y build\palm\sharm.dll "%%D\" > nul
)
exit /b 0
