@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem Fetch the SDL2 development files for MSVC into third_party\SDL2 (not kept in git).
setlocal
set VER=2.32.10
cd /d "%~dp0.."
if exist third_party\SDL2\include\SDL.h (echo SDL2 is already in third_party\SDL2 & exit /b 0)
if not exist third_party mkdir third_party
set ZIP=%TEMP%\SDL2-devel-%VER%-VC.zip
curl -L -f -o "%ZIP%" https://github.com/libsdl-org/SDL/releases/download/release-%VER%/SDL2-devel-%VER%-VC.zip || exit /b 1
"%SystemRoot%\System32\tar.exe" -xf "%ZIP%" -C third_party || exit /b 1
move third_party\SDL2-%VER% third_party\SDL2 >nul || exit /b 1
del "%ZIP%"
echo SDL2 %VER% is in third_party\SDL2
