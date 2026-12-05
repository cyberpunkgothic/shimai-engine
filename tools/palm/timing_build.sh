#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# The timing build for the handheld (run from Git Bash on Windows): the ARM block with
# -DSHIMAI_TIMING (src/palm/arm/shplay.c: where the game's time goes, in /SHIMAI/log.txt, a
# line for each transition of 0.2 s or more and one every 30 s), the app as usual ->
# Shimai-timing.prc in the project folder (the same app: it replaces Shimai.prc when installed).
# tools/palm/palm_build.sh builds the ordinary block again afterwards.
set -e
cd "$(dirname "$0")/../.."
ARM_EXTRA=-DSHIMAI_TIMING bash tools/palm/arm_build.sh
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-24.04 -- make -C /mnt/c/Projects/shimai-engine/src/palm/app \
  OUT=../../../build/palm/app_timing
cp build/palm/app_timing/Shimai.prc Shimai-timing.prc
ls -l Shimai-timing.prc
