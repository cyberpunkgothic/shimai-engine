/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the music (the desktop's sh_music.c, its FM and CD modes),
 * mono, 16-bit, at SHMUS_RATE:
 *   - FM: the game's own PMDIBM.COM on the 8086 interpreter (sh_pmd) driving the emulated
 *     YM3812 (sh_opl, ymfm), resampled from the chip's 49716 Hz.
 *   - CD: the Memorial Collection's recordings (shcd.c, libmad), streamed from the card by the
 *     game, the two channels mixed and resampled from the recording's rate.  A song with no
 *     recording (3SIS's START1 and START2) is played in FM instead, as the desktop does when it
 *     has no GS.
 *
 * Two threads: the game (shplay.c) sends the songs' commands; the output renders (on the
 * handheld the Sound Manager's thread, through the block's native stream callback; in the
 * simulator the game itself, into a ring the app's 68k callback reads).  Only the renderer
 * touches the driver, the chip, and the decoder once it has started: a command waits in the
 * mailbox (req != done) until the next render takes it, and the game sends no other until then
 * (shmus_busy). */
#ifndef SHMUSIC_H
#define SHMUSIC_H

#include "sh_types.h"
#include "sh_pmd.h"
#include "sh_opl.h"                /* (src/host) */
#include "shcd.h"

#define SHMUS_RATE 44100ul
#define SHMUS_CHIP_N 256           /* the chip's samples rendered at a time */

enum { SHMUS_PLAY = 1, SHMUS_FADE, SHMUS_STOP, SHMUS_CD };
enum { SHMUS_OFF = 0, SHMUS_FM, SHMUS_CDPLAY };   /* what the renderer plays */

typedef struct {
    sh_pmd pmd;
    sh_opl *opl;
    shcd *cd;                      /* CD mode's decoder (the game's), or 0 */
    /* the mailbox: the game fills it and counts req up; the renderer acts and sets done = req */
    volatile sh_u32 req, done;
    volatile int cmd, arg;
    const sh_u8 *volatile song;
    volatile sh_u32 song_len;
    /* the renderer's */
    int playing;                   /* SHMUS_OFF, _FM, _CDPLAY */
    sh_s16 chip[SHMUS_CHIP_N];
    sh_u32 chip_have, chip_pos;
    sh_u32 frac, step;             /* 16.16: the chip's samples an output sample */
    sh_u32 rem, step_rem;          /* (the step's remainder, carried: exact over a song) */
    sh_s16 cur, next;              /* the chip's samples on either side of the output's */
    int cd_primed;                 /* CD: how many of the first two frames are in cd_cur, cd_next */
    sh_u32 cd_frac, cd_step, cd_rem, cd_step_rem;
    sh_s16 cd_cur, cd_next;
    sh_u32 gain;                   /* the output's gain now, 16.16 (0: not yet set; loud()) */
} shmus;

/* The driver installed (com: PMDIBM.COM, mem: SH_PMD_MEM bytes, both the caller's; the OPL
 * from operator new).  SH_OK, or the game plays silent. */
int  shmus_init(shmus *m, sh_u8 *mem, const sh_u8 *com, sh_u32 len);
void shmus_free(shmus *m);
/* The game: a command still waits for the renderer */
int  shmus_busy(const shmus *m);
/* The game: a command (not while busy).  SHMUS_PLAY: song (an .M file, kept until the
 * renderer has taken it: !shmus_busy) in FM, SHMUS_CD: a recording from m->cd (its bytes put in
 * only after the renderer has taken this: shcd_start), SHMUS_FADE: arg the speed (FM; CD
 * stops dead, as KENJI's CDM.COM did), SHMUS_STOP. */
void shmus_send(shmus *m, int cmd, int arg, const sh_u8 *song, sh_u32 len);
/* The output: n samples at SHMUS_RATE (n 0: only the command taken) */
void shmus_render(shmus *m, sh_s16 *out, sh_u32 n);

#endif
