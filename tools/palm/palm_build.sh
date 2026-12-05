#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Build Shimai Engine for the Palm (run from Git Bash on Windows):
#   1. the ARM block and its resources (tools/palm/arm_build.sh)
#   2. the simulator's x86 copy of it (tools/palm/sim_dll.bat; copied beside the TX simulator)
#   3. the launcher's icon (tools/palm/palm_icon.py, from src/palm/app/art/SAKU.ICO)
#   4. the 68k app and the .prc (src/palm/app, in WSL) -> build/palm/app/Shimai.prc
#   5. Shimai.prc copied to the project folder (the latest build is kept there)
set -e
cd "$(dirname "$0")/../.."
bash tools/palm/arm_build.sh
rm -f build/palm/sharm.dll
cmd //c "$(cygpath -w "$PWD/tools/palm/sim_dll.bat")" 2>&1 | grep -v -e vswhere -e "operable program" || true
[ -f build/palm/sharm.dll ] || { echo "simulator DLL not built"; exit 1; }
python tools/palm/palm_icon.py
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-24.04 -- make -C /mnt/c/Projects/shimai-engine/src/palm/app
cp build/palm/app/Shimai.prc .
ls -l Shimai.prc
