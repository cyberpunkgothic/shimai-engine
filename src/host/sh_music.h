/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the music (doc/music.md), in one of its modes:
 *  - FM: as the DOS programs play it: KAJA's PMDIBM.COM (sh_pmd) driving an emulated YM3812
 *    (sh_opl), the .M files; mono at SH_OPL_RATE.
 *  - GS: the .MID files on an emulated Roland SC-55mk2 (sh_gs), sequenced by sh_smf; stereo
 *    at SH_GS_RATE.
 *  - PC-98: as the PC-98 releases play it: Packen Software's NAX (sh_nax) driving an emulated
 *    YM2203 (PC-9801-26K; The Three Sisters' Story, Runaway City) or YM2608 (PC-9801-86;
 *    Season of the Sakura) (sh_opn), the .O files and TONES.DTA; stereo at SH_NAX_RATE.
 *  - CD: recordings, as Season of the Sakura's CD version plays its CD's tracks (CDM.COM): the
 *    Memorial Collection's MP3 files (sh_mp3), each repeated; stereo at the rate given.  A
 *    song with no recording (3SIS's start-up jingles) plays in another mode instead (alt).
 * The game's song calls are the same in all three.  No platform code: the host loads the files and
 * calls sh_music_render from its audio output, under its audio lock. */
#ifndef SH_MUSIC_H
#define SH_MUSIC_H

#include "sh_pmd.h"
#include "sh_opl.h"
#include "sh_gs.h"
#include "sh_smf.h"
#include "sh_opn.h"
#include "sh_mp3.h"
#include "../core/sh_nax.h"

#define SH_MUSIC_FM 0
#define SH_MUSIC_GS 1
#define SH_MUSIC_PC98 2
#define SH_MUSIC_CD 3
#define SH_MUSIC_MODES 4

typedef struct sh_music_s {
    sh_u8   mode;                  /* SH_MUSIC_FM, SH_MUSIC_GS, SH_MUSIC_PC98, or SH_MUSIC_CD */
    sh_u8   on;                    /* the driver is installed / the module is there */
    sh_s16  current;               /* the song the program last asked for ([0x232] in MEI) */
    /* FM */
    sh_pmd *pmd;
    sh_opl *opl;
    sh_u8  *mem;
    /* GS */
    sh_gs  *gs;
    sh_u8   booted;                /* sh_music_boot done: the module may be run */
    sh_smf  smf;
    sh_u8  *mid;                   /* the song's file (a copy) */
    sh_u8   playing, start, stop;  /* a song plays; one is to start; all to stop */
    sh_u8   loops;                 /* it plays round again at its end (as its FM song) */
    uint64_t base;                 /* the module's time the song (this time round) started */
    sh_smf_event ev;               /* the next event to send */
    sh_u8   have_ev;
    sh_u8   fading;                /* the fade-out: steps as PMD's (see sh_music.c) */
    sh_u32  fade_frames;           /* frames since it was asked for */
    sh_u8   ref_timing;            /* tests: events at Nuked-SC55's renderer's times, after its
                                      12 s power-on (set before sh_music_boot) */
    /* PC-98 */
    sh_nax *nax;
    sh_opn *opn;
    sh_u8  *nax_mem;
    int   (*file)(void *ctx, const char *name, const sh_u8 **data, sh_u32 *len);
    void   *file_ctx;
    /* CD */
    sh_mp3 *mp3;                   /* the song's recording */
    sh_u32  cd_rate;               /* the output's rate */
    sh_u32  step, frac;            /* the recording's frames an output frame, in 1/65536 */
    sh_s16  cur[2], next[2];       /* the recording's frames on either side of the output's */
    sh_s16  cd_buf[2 * 1152];      /* frames read, not yet used */
    sh_u32  cd_have, cd_pos;
    struct sh_music_s *alt;        /* the mode a song with no recording plays in (GS or FM; the
                                      host's, set up by it), or NULL */
    sh_u8   on_alt;                /* the song plays in alt */
} sh_music;

/* FM: com is PMDIBM.COM, installed as the games' batch files start it.  SH_OK, or the game
 * plays silent (the DOS programs do the same without the driver) */
int  sh_music_init(sh_music *m, const sh_u8 *com, sh_u32 len);
/* GS: the SC-55mk2 from the user's ROMs in romdir.  SH_OK, or SH_ERR_DATA (no module: the
 * host falls back to FM).  Then sh_music_boot, which takes a while (sh_gs_boot) and may run
 * on another thread; once it returns, the host sets booted = 1 under its audio lock.  Until
 * then the output is silent, and songs asked for wait. */
int  sh_music_init_gs(sh_music *m, const char *romdir);
void sh_music_boot(sh_music *m);
/* PC-98: com is NAX.COM (4.06 for the YM2203, 6.26 for the YM2608), installed with opts as
 * the PC-98 releases' HD.BAT starts it (" -b00 -o20 -f9 -t"; Sakura " -b00 -o28 -f9 -t").
 * opna: the YM2608, with rom its rhythm samples (the user's copy, or NULL: no drums).  file
 * gives NAX the game's files by name (TONES.DTA, the songs); they must stay until the next
 * call.  SH_OK, or SH_ERR_DATA (the host falls back to FM). */
int  sh_music_init_pc98(sh_music *m, const sh_u8 *com, sh_u32 len, const char *opts, int opna,
                        const sh_u8 *rom, sh_u32 rom_len,
                        int (*file)(void *ctx, const char *name, const sh_u8 **data, sh_u32 *len),
                        void *ctx);
/* CD: the output at rate (the recordings' own, or they are resampled) */
int  sh_music_init_cd(sh_music *m, sh_u32 rate);
void sh_music_free(sh_music *m);

/* The programs' song call (MEI 0x9A2C, J_ADV1 0x9C2C, T_ADV1 0x9C58): 0, 0xFF, or -1 fades
 * the music out (INT 60h AH=2, speed 0x40; PC-98: NAX's AH=3, at its -f9 speed, as the PC-98
 * programs call it); the song already asked for goes on; another is played.  Returns 1 when song n is to be loaded and given to sh_music_play (the program's
 * file name for it, with .MID in place of .M in GS mode). */
int  sh_music_song(sh_music *m, int n);
/* FM: the .M file.  GS: the .MID file, and loops as the FM song does (sh_pmd_song_loops on
 * the song's .M: 0 plays it once, as PMD plays Runaway City's opening theme) */
void sh_music_play(sh_music *m, const sh_u8 *data, sh_u32 len);
void sh_music_play_gs(sh_music *m, const sh_u8 *mid, sh_u32 len, int loops);
/* PC-98: the song's .O file by name (NAX reads it, through file) */
void sh_music_play_pc98(sh_music *m, const char *name);
/* CD: the song's recording, played round again at its end if loops (CDM's AH=2, AL=0: the
 * track repeated); NULL: silence (a song with no recording).  Song 0, 0xFF, or -1 stops it at
 * once, as Sakura's CD version does (CDM's AH=4: the drive's stop; there is no fade) */
void sh_music_play_cd(sh_music *m, const sh_u8 *mp3, sh_u32 len, int loops);
/* CD: the song plays in alt (the host has given it the song), resampled to the CD's rate; its
 * fade and stop are alt's */
void sh_music_play_cd_alt(sh_music *m);
/* The music stopped at once (INT 60h AH=1: MEI 0x1116:0x1, after Runaway City's ending;
 * NAX's AH=1 too) */
void sh_music_stop(sh_music *m);
/* The output: SH_OPL_RATE mono (FM), SH_GS_RATE stereo (GS), SH_NAX_RATE stereo (PC-98) or
 * the rate given, stereo (CD) */
sh_u32 sh_music_rate(const sh_music *m);
int    sh_music_channels(const sh_music *m);
/* n frames (n samples mono, or n left/right pairs) */
void sh_music_render(sh_music *m, sh_s16 *out, sh_u32 n);

#endif
