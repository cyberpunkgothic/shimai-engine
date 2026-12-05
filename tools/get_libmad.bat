@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem Fetch libmad 0.15.1b (Underbit Technologies, GPL-2.0-or-later), the fixed-point MP3 decoder
rem the Palm's CD music uses, into third_party\libmad (not kept in git).  Checked against its
rem SHA-256.
setlocal
set SUM=bbfac3ed6bfbc2823d3775ebb931087371e142bb0e9bb1bee51a76a6e0078690
cd /d "%~dp0.."
if exist third_party\libmad\layer3.c (echo libmad is already in third_party\libmad & exit /b 0)
if not exist third_party mkdir third_party
set TGZ=%TEMP%\libmad-0.15.1b.tar.gz
curl -L -f -o "%TGZ%" https://downloads.sourceforge.net/project/mad/libmad/0.15.1b/libmad-0.15.1b.tar.gz || exit /b 1
certutil -hashfile "%TGZ%" SHA256 | findstr /i /c:"%SUM%" >nul || (echo libmad: wrong checksum & del "%TGZ%" & exit /b 1)
"%SystemRoot%\System32\tar.exe" -xzf "%TGZ%" -C third_party || exit /b 1
move third_party\libmad-0.15.1b third_party\libmad >nul || exit /b 1
del "%TGZ%"
echo libmad 0.15.1b is in third_party\libmad
