/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the Roland SC-55mk2 the GS music plays on (doc/music.md), emulated by
 * Nuked-SC55 (third_party/nukedsc55, C++) from the user's own ROMs.  A C interface, so the
 * rest of Shimai Engine stays C. */
#ifndef SH_GS_H
#define SH_GS_H

#include <stdint.h>
#include "sh_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SH_GS_RATE    66207        /* the SC-55mk2's output rate (stereo frames a second) */
#define SH_GS_STEP_NS 500          /* the emulator's time a step, as its own renderer takes it */

typedef struct sh_gs sh_gs;

/* The SC-55mk2 from the ROMs in romdir (rom1.bin, rom2.bin, rom_sm.bin, waverom1.bin,
 * waverom2.bin); NULL if they are missing or not an SC-55mk2's */
sh_gs *sh_gs_new(const char *romdir);
void   sh_gs_free(sh_gs *g);
/* Power on: a GS reset, then 5 s of the module's time (about 0.65 s of work on a desktop
 * PC); its firmware answers after 4.7 s.  renderer: 12 s instead, as Nuked-SC55's own
 * renderer does (for comparing with it).  Call once before anything else. */
#define SH_GS_BOOT_STEPS     10000000L   /* 5 s */
#define SH_GS_BOOT_STEPS_REF 24000000L   /* 12 s, the renderer's */
void   sh_gs_boot(sh_gs *g, int renderer);
/* MIDI bytes to the module's input */
void   sh_gs_midi(sh_gs *g, const sh_u8 *data, sh_u32 n);
/* Run the module until its time reaches until_ns or max frames are out (stereo, interleaved
 * 16-bit, as the renderer writes them); returns the frames written */
sh_u32 sh_gs_run(sh_gs *g, uint64_t until_ns, sh_s16 *out, sh_u32 max);
/* The module's time since power-on was done, in ns */
uint64_t sh_gs_time(const sh_gs *g);

#ifdef __cplusplus
}
#endif

#endif
