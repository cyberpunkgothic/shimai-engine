/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the PC-98 releases' music driver, run as it is.  The PC-98 games play their
 * songs (.O files, with the voices in TONES.DTA) with Packen Software's NAX (NAX.COM, "Public
 * copy & use free"), which drives the sound board's Yamaha chip: the YM2203 of the
 * PC-9801-26K (The Three Sisters' Story, Runaway City: NAX 4.06S23) or the YM2608 of the
 * PC-9801-86 (Season of the Sakura: NAX 6.26).  Shimai Engine runs that program on its 8086
 * interpreter (sh_x86) in a small imitation of a PC-98 and of DOS: it installs itself as on
 * the PC-98 (resident, INT 60h its functions, the chip's timer A interrupt its clock) and
 * reads its files through DOS.  See doc/music.md.
 *
 * The caller then drives it: the games' calls (play a file, fade, stop: INT 60h AH=0Ah, 3,
 * 1, as the PC-98 programs make them), and the chip, whose timer interrupt runs NAX.
 * sh_nax_render does the timing. */
#ifndef SH_NAX_H
#define SH_NAX_H

#include "sh_x86.h"

#define SH_NAX_MEM     0x20000ul    /* the imitation PC-98's memory, 128 KB */
#define SH_NAX_RATE    55466ul      /* the chip's output rate (sh_opn) */
#define SH_NAX_PENDING 8192         /* frames made outside sh_nax_render, kept for it */
#define SH_NAX_FILES   4

typedef struct {
    sh_x86 cpu;
    sh_u8 *mem;                    /* SH_NAX_MEM bytes, the caller's */
    /* the host: the chip (board port offsets 0-3), rendering up to n stereo frames (stopping
     * after the frame its interrupt line goes up in), and its interrupt line; the files */
    void  *ctx;
    void  (*chip_write)(void *ctx, int offset, sh_u8 v);
    sh_u8 (*chip_read)(void *ctx, int offset);
    sh_u32 (*chip_render)(void *ctx, sh_s16 *out, sh_u32 n);
    int   (*chip_irq)(void *ctx);
    /* a file of the game's (TONES.DTA, a song): SH_OK and its bytes (kept by the host) */
    int   (*file)(void *ctx, const char *name, const sh_u8 **data, sh_u32 *len);
    sh_u8  opna;                   /* the board has the YM2608 (the 86) */

    struct { const sh_u8 *d; sh_u32 len, pos; } fh[SH_NAX_FILES];
    sh_u8  installed;
    sh_u8  vector;                 /* the timer interrupt's vector NAX took */
    sh_u8  unknown;                /* the last DOS function it asked for that isn't here */
    sh_u8  in_call;
    sh_u8  rise;                   /* the chip's interrupt went up: NAX's handler is due */
    sh_u8  imr[2];                 /* the interrupt controllers' masks (ports 02h, 0Ah): NAX
                                      stops a song by masking its interrupt */
    sh_u32 call_start;             /* the interpreter's count when the call began */
    sh_u32 call_frames;            /* the frames of it already made */
    sh_u32 waits;                  /* the time its port accesses took in the call, beyond
                                      their instructions (in instructions) */
    sh_s16 *out;                   /* in sh_nax_render: where the next frame goes, */
    sh_u32 left;                   /* how many are still to come */
    sh_s16 pend[SH_NAX_PENDING * 2];
    sh_u32 npend;
    long   steps;
} sh_nax;

/* Install NAX: com is the file (kept by the caller), opts its command line (" -b00 -o20 -f9
 * -t", the games' HD.BAT).  SH_OK when it stayed resident. */
int  sh_nax_init(sh_nax *n, sh_u8 *mem, const sh_u8 *com, sh_u32 len, const char *opts);
/* The PC-98 programs' calls (J_ADV1 0xCF75..): play the song file name (AH=0Ah, NAX reads
 * it), fade it out (AH=3), stop (AH=1) */
int  sh_nax_play(sh_nax *n, const char *name);
void sh_nax_fade(sh_nax *n);
void sh_nax_stop(sh_nax *n);
/* n stereo frames at SH_NAX_RATE, NAX's timer interrupts run where they fall */
void sh_nax_render(sh_nax *n, sh_s16 *out, sh_u32 frames);

#endif
