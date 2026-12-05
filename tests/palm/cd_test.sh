#!/bin/sh
# Build tests/palm/cd_test.c (the Palm's CD decoder against the desktop's) with the PC's gcc and
# run it on each recording given:  sh tests/palm/cd_test.sh FILE.mp3 ...   (from the project
# folder; in WSL or any shell with gcc).  Needs third_party/libmad and third_party/minimp3.
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/palm
M=third_party/libmad
gcc -O2 -g -w -DFPM_64BIT -DHAVE_CONFIG_H -Isrc/palm/arm/mad -I$M -Isrc/core -Isrc/host -Isrc/palm/arm \
  -Ithird_party/minimp3 -o build/palm/cd_test tests/palm/cd_test.c src/palm/arm/shcd.c src/host/sh_mp3.c \
  $M/bit.c $M/fixed.c $M/frame.c $M/huffman.c $M/layer12.c $M/layer3.c $M/stream.c $M/synth.c $M/timer.c -lm
rc=0
for f in "$@"; do build/palm/cd_test "$f" || rc=1; done
exit $rc
