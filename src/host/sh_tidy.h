/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine on the desktop: a game folder tidied by the core's lists (sh_clean.h): the
 * superfluous files deleted, and pictures and scripts at the top level moved into GRA\ and OVL\
 * (Runaway City's), so every game's folder has the same layout.  The player does it at start-up
 * (shimai.c); shtool clean lists it, or does it. */
#ifndef SH_TIDY_H
#define SH_TIDY_H

typedef struct {
    int game;                    /* SH_GAME_*, 0: not a game folder */
    unsigned long n[4];          /* files a verdict (SH_CLEAN_*: kept, removed, left, moved) */
    double bytes[4];
    int failed;                  /* removals or moves that failed */
} sh_tidy_result;

/* each file not simply kept: its verdict (SH_CLEAN_*), its path in the game folder, why, and
   whether doing it failed (the system's reason then in why) */
typedef void (*sh_tidy_note)(void *ctx, int verdict, const char *path, const char *why, int failed);

/* act 0 lists only.  spare: top-level names never touched (0-ended list, or 0): the player's
   own files when it lives in the game's folder (its PMDIBM.COM).  Returns r->game. */
int sh_tidy(const char *dir, int target, int act, const char *const *spare, sh_tidy_note note,
            void *ctx, sh_tidy_result *r);

#endif
