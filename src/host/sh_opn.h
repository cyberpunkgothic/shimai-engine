/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the PC-98's FM sound chips, emulated by ymfm (Aaron Giles, BSD-3-Clause),
 * behind a C interface: the YM2203 (OPN) of the PC-9801-26K board, for The Three Sisters'
 * Story and Runaway City, and the YM2608 (OPNA) of the PC-9801-86 board, for Season of the
 * Sakura.  With the chip's own timers, interrupt line, and busy flag, which NAX (sh_nax)
 * relies on.  Stereo, 16-bit, at SH_OPN_RATE. */
#ifndef SH_OPN_H
#define SH_OPN_H

#include "sh_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SH_OPN_2203 2203
#define SH_OPN_2608 2608
#define SH_OPN_RATE 55466          /* 3993600 Hz / 72 (the 26K), = 7987200 / 144 (the 86) */

typedef struct sh_opn sh_opn;

/* rom: the YM2608's rhythm samples (its 8 KB internal ROM), the user's own copy, or NULL
 * (the rhythm part is then silent); kept by the caller. */
sh_opn *sh_opn_new(int type, const sh_u8 *rom, sh_u32 rom_len);
void    sh_opn_free(sh_opn *o);
/* The board's ports, as offsets: 0 address, 1 data (the YM2203 part / the YM2608's first
 * half), 2 address, 3 data (the YM2608's second half) */
void    sh_opn_write(sh_opn *o, int offset, sh_u8 v);
sh_u8   sh_opn_read(sh_opn *o, int offset);
/* Render up to n stereo frames; stops early once the chip's interrupt line goes up (after
 * the frame it went up in), returning the frames made */
sh_u32  sh_opn_render(sh_opn *o, sh_s16 *out, sh_u32 n);
int     sh_opn_irq(const sh_opn *o);

#ifdef __cplusplus
}
#endif

#endif
