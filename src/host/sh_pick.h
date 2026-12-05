/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* The random choices of the test runs (shimai --autoplay, shrender, shcon): the same numbers on
 * every system, so a run from a seed takes the same route through a game everywhere.  It is
 * Microsoft's C rand(), which the first Windows builds used (so their frames still match); the
 * C library's own rand() differs between Windows, Linux, and macOS.  The games' own random
 * numbers are the program's Borland generator, in the core (sh_petals.c). */
#ifndef SH_PICK_H
#define SH_PICK_H

static unsigned long sh_pick_state = 1;

static void sh_pick_seed(unsigned long seed) { sh_pick_state = seed & 0xFFFFFFFFUL; }

/* 0 .. n-1 */
static int sh_pick(int n)
{
    sh_pick_state = (sh_pick_state * 214013UL + 2531011UL) & 0xFFFFFFFFUL;
    return (int)((sh_pick_state >> 16) & 0x7FFF) % n;
}

#endif
