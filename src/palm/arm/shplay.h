/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the player (the desktop's src/host/sdl/shimai.c, its game loop,
 * as native ARM code).  See shplay.c. */
#ifndef SHPLAY_H
#define SHPLAY_H

#include "sharm_api.h"

typedef unsigned long (*sh_call68k)(const void *emul, unsigned long fn, const void *args,
                                    unsigned long argsize);

/* Play the game until the player leaves.  SA_OK, or SA_ERR_* (an HO_ALERT has said why).
 * *peak, *size: the arena's peak use and its size. */
int shp_run(const ShArmRun *run, const void *emul, sh_call68k call68k,
            unsigned long *peak, unsigned long *size);

#endif
