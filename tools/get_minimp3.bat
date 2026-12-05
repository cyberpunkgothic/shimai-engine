@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
rem Fetch minimp3 (lieff, CC0 1.0: public domain), the MP3 decoder the CD music mode uses, into
rem third_party\minimp3 (not kept in git).  Pinned to one commit.
setlocal
set REV=48e3a085f0e1a99446b34614e1e7f17f09dc2e82
cd /d "%~dp0.."
if exist third_party\minimp3\minimp3_ex.h (echo minimp3 is already in third_party\minimp3 & exit /b 0)
if not exist third_party mkdir third_party
set ZIP=%TEMP%\minimp3-%REV%.zip
curl -L -f -o "%ZIP%" https://github.com/lieff/minimp3/archive/%REV%.zip || exit /b 1
"%SystemRoot%\System32\tar.exe" -xf "%ZIP%" -C third_party || exit /b 1
move third_party\minimp3-%REV% third_party\minimp3 >nul || exit /b 1
del "%ZIP%"
echo minimp3 %REV% is in third_party\minimp3
