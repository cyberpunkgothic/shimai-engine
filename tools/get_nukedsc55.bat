@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem
rem Fetch Nuked-SC55 (nukeykt, J.C. Moyer's library fork; GPL-2.0-or-later), the Roland
rem SC-55mk2 emulation the GS music plays on, into third_party\nukedsc55 (not kept in git).
rem Pinned to release 0.7.0's commit.  The SC-55mk2's ROMs are the user's own: ROMs\SC-55mk2\.
setlocal
set REV=02f6e3d7bad89af33514bd48211bb950f8ad0e6b
cd /d "%~dp0.."
if exist third_party\nukedsc55\src\backend\emu.h (echo Nuked-SC55 is already in third_party\nukedsc55 & exit /b 0)
if not exist third_party mkdir third_party
set ZIP=%TEMP%\nukedsc55-%REV%.zip
curl -L -f -o "%ZIP%" https://github.com/jcmoyer/Nuked-SC55/archive/%REV%.zip || exit /b 1
"%SystemRoot%\System32\tar.exe" -xf "%ZIP%" -C third_party || exit /b 1
move third_party\Nuked-SC55-%REV% third_party\nukedsc55 >nul || exit /b 1
del "%ZIP%"
echo Nuked-SC55 %REV% is in third_party\nukedsc55
