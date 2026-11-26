/* Shimai Engine: a game folder on a desktop system (C stdio), shared by the player and the
 * test tools.  Finds which game a folder holds, opens its files whatever their case and
 * whether they sit in GRA\ / OVL\ or beside the program, and serves pictures and animation
 * records to the compositor. */
#ifndef SH_FILES_H
#define SH_FILES_H

#include <stdio.h>
#include "../core/sh_compose.h"

#define SH_MAX_EXE_ANIMS 64

typedef struct {
    char   dir[1024];
    int    ver;                      /* script version: 3 (Sakura) or 2 (3SIS, Runaway City) */
    const char *id;                  /* "Sakura", "3SIS", "Runaway" (save folder names) */
    const char *title;
    const char *program;             /* T_ADV1.EXE, J_ADV1.EXE, MEI.EXE */
    const char *first;               /* the first script */
    const char *frame;               /* the frame picture: FREFRE, FLERIN, MEIF */
    double hz;                       /* the game timer, until songs set it (quirks.md Q5) */
    const sh_u8 *icon_seq;           /* the key icon's frame sequence */
    int    icon_n;
    sh_anim anims[SH_MAX_EXE_ANIMS]; /* v2: the animation records in the program */
    int    n_anims;
} sh_files;

/* Look at DIR and fill f in.  SH_OK, or SH_ERR_DATA when it holds none of the games. */
int sh_files_open_game(sh_files *f, const char *dir);

/* Open NAME+EXT (any case) in SUB ("GRA/", "OVL/" or "") of the game folder, or beside the
 * program when it isn't in SUB.  NULL when there is no such file. */
FILE *sh_files_open(const sh_files *f, const char *sub, const char *name, const char *ext);

/* Read the whole of an open file and close it; *len gets its size.  free() the result. */
sh_u8 *sh_files_load(FILE *fp, sh_u32 *len);

/* The compositor's side: pictures and animation records from this folder. */
void sh_files_gfx_host(sh_files *f, sh_gfx_host *host);

#endif
