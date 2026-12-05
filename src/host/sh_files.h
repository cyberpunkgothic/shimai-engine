/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: a game folder on a desktop system (C stdio), shared by the player and the
 * test tools.  Finds which game a folder holds, opens its files whatever their case and
 * whether they sit in GRA\ / OVL\ or beside the program, and serves pictures and animation
 * records to the compositor. */
#ifndef SH_FILES_H
#define SH_FILES_H

#include <stdio.h>
#include "../core/sh_compose.h"

#define SH_MAX_EXE_ANIMS 64

/* The game timer of all three programs: the real-time clock's periodic interrupt (INT 70h,
 * 1024 Hz, kept running with the BIOS event wait INT 15h AH=83h), one tick every tenth
 * interrupt.  It does not change with the music. */
#define SH_TIMER_HZ 102.4

typedef struct {
    char   dir[1024];
    int    ver;                      /* script version: 3 (Sakura) or 2 (3SIS, Runaway City) */
    const char *id;                  /* "Sakura", "3SIS", "3SIS-1.0" (the floppy release),
                                        "Runaway" (save folder names) */
    const char *title;
    const char *program;             /* T_ADV1.EXE, J_ADV1.EXE, MEI.EXE */
    const char *first;               /* the first script */
    const char *frame;               /* the frame picture: FREFRE, FLERIN, MEIF */
    double hz;                       /* the game timer: SH_TIMER_HZ */
    const sh_u8 *icon_seq;           /* the key icon's frame sequence */
    int    icon_n;
    sh_anim anims[SH_MAX_EXE_ANIMS]; /* v2: the animation records in the program */
    int    n_anims;
    sh_u32 data;                     /* where the program's data segment starts in its file */
    char   hero[16];                 /* %001, the hero's name as the program starts with it */
    char   save_prefix[12];          /* the save files' name before the slot: "SSSDATA" */
} sh_files;

/* Look at DIR and fill f in.  SH_OK, or SH_ERR_DATA when it holds none of the games. */
int sh_files_open_game(sh_files *f, const char *dir);

/* Open NAME+EXT (any case) in SUB ("GRA/", "OVL/", or "") of the game folder, or beside the
 * program when it isn't in SUB.  NULL when there is no such file. */
FILE *sh_files_open(const sh_files *f, const char *sub, const char *name, const char *ext);

/* Read the whole of an open file and close it; *len gets its size.  free() the result. */
sh_u8 *sh_files_load(FILE *fp, sh_u32 *len);

/* A save file: <base>/Saves/<id>/<save_prefix><slot>.000, base being Shimai Engine's own
 * folder (with its separator at the end, as SDL_GetBasePath gives it).  mode "wb" makes the
 * folders first.  NULL when the game has no save prefix or the file can't be opened. */
FILE *sh_files_save(const sh_files *f, const char *base, int slot, const char *mode);
/* Another file kept with the saves (Sakura's CDATA.000): <base>/Saves/<id>/<name> */
FILE *sh_files_save_named(const sh_files *f, const char *base, const char *name, const char *mode);

/* The compositor's side: pictures and animation records from this folder. */
void sh_files_gfx_host(sh_files *f, sh_gfx_host *host);

#endif
