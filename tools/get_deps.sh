#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
# Fetch the outside parts the Linux and macOS build needs into third_party/, at the same
# versions as tools\get_ymfm.bat, get_nukedsc55.bat, and get_minimp3.bat (none kept in git).
# SDL2 comes from the system instead: on Debian or Ubuntu `sudo apt install libsdl2-dev`, on
# Fedora `sudo dnf install SDL2-devel`, on macOS `brew install sdl2`.
set -e
cd "$(dirname "$0")/.."
mkdir -p third_party

fetch() {   # name, GitHub owner/repo, commit, folder, a file that shows it's there
    if [ -f "third_party/$4/$5" ]; then echo "$1 is already in third_party/$4"; return; fi
    tmp=$(mktemp -d)
    curl -L -f -o "$tmp/src.tar.gz" "https://github.com/$2/archive/$3.tar.gz"
    tar -xzf "$tmp/src.tar.gz" -C "$tmp"
    rm -rf "third_party/$4"
    mv "$tmp"/*-"$3" "third_party/$4"
    rm -rf "$tmp"
    echo "$1 $3 is in third_party/$4"
}

fetch ymfm aaronsgiles/ymfm 81aec25ccbb98f4873a255f7551ac4dadac59b4a ymfm src/ymfm_opl.h
fetch Nuked-SC55 jcmoyer/Nuked-SC55 02f6e3d7bad89af33514bd48211bb950f8ad0e6b nukedsc55 src/backend/emu.h
fetch minimp3 lieff/minimp3 48e3a085f0e1a99446b34614e1e7f17f09dc2e82 minimp3 minimp3_ex.h
