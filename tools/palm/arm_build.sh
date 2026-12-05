#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Build the ARM block (run from Git Bash on Windows):
#   build/palm/sharm.elf  ordinary ARM code linked at address 0, its relocation records kept
#   build/palm/sharm.bin  packed by tools/palm/blob_pack.py (layout: src/palm/arm/sharm_api.h)
#   build/palm/res/       sharm.bin split into 'armc' resources + core.rcp (tools/palm/core_rcp.py)
# ARMv5TE, software floating point: the handhelds Shimai Engine runs on (Palm TX, Tungsten T3 and
# T5, LifeDrive: 480x320 and Palm's landscape calls) all have XScale processors, and the app
# refuses any other (decided 28 November 2026).  The block is 8-byte aligned (ldrd/strd need it on the
# XScale).  No C library: the core needs none, and sharm.c gives what GCC calls by itself.  The xPack
# arm-none-eabi GCC in %LOCALAPPDATA%\Programs\PalmDev (as the SID player).  -ffixed-r9: Palm OS
# keeps its own pointer in r9, which must be as it was when the block calls back into the OS.
set -e
cd "$(dirname "$0")/../.."
G="$LOCALAPPDATA/Programs/PalmDev/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin"
OUT=build/palm
mkdir -p $OUT/arm $OUT/res
FLAGS="-O2 -march=armv5te -mtune=xscale -marm -mfloat-abi=soft -fsigned-char -ffixed-r9 -ffreestanding
  -ffunction-sections -fdata-sections -Wall -Wno-unused-function -Isrc/core -Isrc/host -Isrc/palm/arm
  -DFPM_ARM -DHAVE_CONFIG_H -Isrc/palm/arm/mad -Ithird_party/libmad $ARM_EXTRA"
# (ARM_EXTRA: more flags, e.g. -DSHIMAI_TIMING from tools/palm/timing_build.sh)
# the FM chip: ymfm (tools/get_ymfm.bat), C++ without exceptions, RTTI, or a runtime (shcxx.cpp)
# (hosted: ymfm's headers want the C++ library's; nothing of it is linked)
CXXFLAGS="${FLAGS/-ffreestanding/} -Ithird_party/ymfm/src -std=c++14 -fno-exceptions -fno-rtti -fno-threadsafe-statics
  -fno-use-cxa-atexit -DNDEBUG -Wno-unused-variable -Wno-format -Wno-array-bounds -Wno-stringop-overflow"
[ -f third_party/ymfm/src/ymfm_opl.h ] || { echo "ymfm missing: run tools\get_ymfm.bat"; exit 1; }
[ -f third_party/libmad/layer3.c ] || { echo "libmad missing: run tools\get_libmad.bat"; exit 1; }
OBJS=""
for f in src/palm/arm/sharm.c src/palm/arm/shplay.c src/palm/arm/shmem.c src/palm/arm/shmusic.c src/palm/arm/shcd.c          src/core/{sh_gra,sh_script,sh_vm,sh_petals,sh_compose,sh_front,sh_x86,sh_pmd,sh_clean,sh_fix}.c; do
  o=$OUT/arm/$(basename ${f%.*}).o
  "$G/arm-none-eabi-gcc.exe" $FLAGS -c $f -o $o
  OBJS="$OBJS $o"
done
# the CD music's MP3 decoder: libmad 0.15.1b (tools/get_libmad.bat), fixed point in ARM code
for f in third_party/libmad/{bit,fixed,frame,huffman,layer12,layer3,stream,synth,timer}.c; do
  o=$OUT/arm/mad_$(basename ${f%.*}).o
  "$G/arm-none-eabi-gcc.exe" $FLAGS -DNDEBUG -w -c $f -o $o
  OBJS="$OBJS $o"
done
for f in src/palm/arm/shcxx.cpp src/host/sh_opl.cpp third_party/ymfm/src/ymfm_opl.cpp; do
  o=$OUT/arm/$(basename ${f%.*}).o
  "$G/arm-none-eabi-g++.exe" $CXXFLAGS -c $f -o $o
  OBJS="$OBJS $o"
done
"$G/arm-none-eabi-gcc.exe" -march=armv5te -marm -mfloat-abi=soft -nostartfiles -nostdlib -static \
  -Wl,-T,src/palm/arm/sharm.ld -Wl,--gc-sections -Wl,--emit-relocs -Wl,--no-warn-rwx-segments \
  $OBJS -lgcc -o $OUT/sharm.elf
python -I tools/palm/blob_pack.py $OUT/sharm.elf $OUT/sharm.bin
python -I tools/palm/core_rcp.py $OUT/sharm.bin $OUT/res
