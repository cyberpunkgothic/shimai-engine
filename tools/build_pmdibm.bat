@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem
rem Rebuild third_party\pmdibm\PMDIBM.COM from KAJA's source with JWasm (fetched, one pinned
rem release, not kept in git) and tools\shpmdibm.asm, and check it is byte for byte the driver
rem the games ship.  Only needed to check that file: the build uses the one in the repository.
setlocal
set JW=v2.21
set WANT=18680fcf9a1ff80e1abec1676ac68d814f588dfc71798baa4fa4c34c4d806a8a
cd /d "%~dp0.."
set JWDIR=%TEMP%\shimai-jwasm-%JW%
if not exist "%JWDIR%\JWasm.exe" (
  if not exist "%JWDIR%" mkdir "%JWDIR%"
  curl -L -f -o "%JWDIR%\jwasm.zip" https://github.com/Baron-von-Riedesel/JWasm/releases/download/%JW%/JWasm_v221_win32.zip || exit /b 1
  "%SystemRoot%\System32\tar.exe" -xf "%JWDIR%\jwasm.zip" -C "%JWDIR%" || exit /b 1
)
if not exist build mkdir build
"%JWDIR%\JWasm.exe" -nologo -bin -Ithird_party\pmdibm -Fo=build\PMDIBM.BIN tools\shpmdibm.asm || exit /b 1
certutil -hashfile build\PMDIBM.BIN SHA256 | findstr /i /x "%WANT%" >nul
if errorlevel 1 (echo build\PMDIBM.BIN differs from the games' PMDIBM.COM & exit /b 1)
copy /y build\PMDIBM.BIN third_party\pmdibm\PMDIBM.COM >nul
echo PMDIBM.COM built from source: identical to the games' copy (SHA-256 %WANT%)
