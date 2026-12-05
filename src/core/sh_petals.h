/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: Season of the Sakura's falling petals, as T_ADV1.EXE does them (doc/petals.md).
 * Twelve 16x16 petals from SAKURA.GRA drift over the whole 640x400 screen, a step every
 * 11 ticks of the 102.4 Hz game timer.  The host draws them: petal i at (x & ~7, y) with frame
 * sh_petals_frame(); frames are 16 pixels apart in SAKURA.GRA, colour 15 see-through. */
#ifndef SH_PETALS_H
#define SH_PETALS_H

#include "sh_types.h"

#define SH_PETALS       12
#define SH_PETAL_TICKS  11      /* a step when more than 10 ticks have passed */
#define SH_TIMER_HZ_X10 1024    /* the game's timer: 102.4 Hz (petals.md) */

typedef struct {
    sh_s16 vx, vy, x, y;
    sh_u8  f;
} sh_petal;

typedef struct {
    sh_petal p[SH_PETALS];
    sh_s16 limit;              /* petals start again below limit - 16 (380 in the opening) */
    sh_u32 *rnd;               /* the program's one Borland rand() state (shared) */
} sh_petals;

void sh_petals_init(sh_petals *ps, int limit, sh_u32 *rnd);
void sh_petals_step(sh_petals *ps);
int  sh_petals_frame(const sh_petal *p);

#endif
