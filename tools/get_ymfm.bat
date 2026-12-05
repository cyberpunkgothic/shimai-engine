@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem Fetch ymfm (Aaron Giles, BSD-3-Clause), the Yamaha FM chip emulator the music uses, into
rem third_party\ymfm (not kept in git).  Pinned to one commit.
setlocal
set REV=81aec25ccbb98f4873a255f7551ac4dadac59b4a
cd /d "%~dp0.."
if exist third_party\ymfm\src\ymfm_opl.h (echo ymfm is already in third_party\ymfm & exit /b 0)
if not exist third_party mkdir third_party
set ZIP=%TEMP%\ymfm-%REV%.zip
curl -L -f -o "%ZIP%" https://github.com/aaronsgiles/ymfm/archive/%REV%.zip || exit /b 1
"%SystemRoot%\System32\tar.exe" -xf "%ZIP%" -C third_party || exit /b 1
move third_party\ymfm-%REV% third_party\ymfm >nul || exit /b 1
del "%ZIP%"
echo ymfm %REV% is in third_party\ymfm
