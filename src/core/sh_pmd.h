/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the games' FM music driver, run as it is.  The DOS releases play their
 * songs (.M files) with KAJA's PMDIBM.COM, which drives the AdLib's YM3812 (OPL2).  Shimai
 * Engine runs the game's own copy of that program on its 8086 interpreter (sh_x86) in a small
 * imitation of DOS and a PC: it installs itself as on DOS (resident, INT 60h its functions,
 * IRQ 0 its timer), and its writes to the chip go to the caller.  See doc/music.md.
 *
 * The caller then drives it: the game's calls (play, stop, fade, as the programs make them
 * through INT 60h), and the timer interrupt at the rate PMD has set the timer chip to.
 * sh_pmd_render does the timing: it runs the interrupts in their places between the chip's
 * samples. */
#ifndef SH_PMD_H
#define SH_PMD_H

#include "sh_x86.h"

#define SH_PMD_MEM   0x20000ul     /* the imitation PC's memory, 128 KB */
#define SH_OPL_RATE  49716ul       /* the YM3812's sample rate: 3579545 Hz / 72 */
#define SH_PIT_HZ    1193182ul     /* the timer chip's clock */

typedef struct {
    sh_x86 cpu;
    sh_u8 *mem;                    /* SH_PMD_MEM bytes, the caller's */
    /* the chip: a register write, and n samples rendered (mono, 16-bit, SH_OPL_RATE) */
    void  *chip_ctx;
    void  (*chip_write)(void *ctx, sh_u8 reg, sh_u8 val);
    void  (*chip_render)(void *ctx, sh_s16 *out, sh_u32 n);

    sh_u8  opl_addr;               /* the register selected at port 0x388 */
    sh_u8  opl_status;             /* its timer flags, as far as detection needs */
    sh_u16 pit_reload;             /* timer chip channel 0: its count (0 = 65536) */
    sh_u8  pit_lsb, pit_mode;      /* the next count byte is the low one; the access mode */
    sh_u8  pit_new;                /* a new count was written: the period starts again */
    sh_u8  pic_mask;
    sh_u8  installed;              /* it stayed resident (INT 21h AH=31h) */
    sh_s32 frac;                   /* timer clocks left before the next interrupt */
    sh_s16 *out;                   /* in sh_pmd_render: where the next sample goes, */
    sh_u32 left;                   /* how many are still to come */
    sh_u32 irq_start;              /* the interpreter's count when the interrupt began */
    sh_u32 irq_clk;                /* the timer clocks of it already rendered */
    long   steps;                  /* instructions run, for debugging */
    sh_u8  unknown;                /* the last DOS function it asked for that isn't here */
} sh_pmd;

/* Install PMDIBM: com is the file (kept by the caller), opts its command line ("/M8 /V1 /E1
 * /K", the games' HD.BAT / start line).  SH_OK when it stayed resident. */
int  sh_pmd_init(sh_pmd *p, sh_u8 *mem, const sh_u8 *com, sh_u32 len, const char *opts);
/* The programs' calls (MEI 0x1116): song (a .M file's bytes) copied into PMD's buffer
 * (INT 60h AH=6) and started (AH=0); stopped (AH=1); faded out at speed (AH=2, AL; the
 * programs use 0x40). */
int  sh_pmd_play(sh_pmd *p, const sh_u8 *song, sh_u32 len);
void sh_pmd_stop(sh_pmd *p);
void sh_pmd_fade(sh_pmd *p, int speed);
/* n samples at SH_OPL_RATE, the timer interrupts run where they fall */
void sh_pmd_render(sh_pmd *p, sh_s16 *out, sh_u32 n);

/* Whether PMD plays the song (an .M file) round again at its end: 1 if one of its parts has
 * a loop point ("L"), 0 if every part just ends (the song plays once), -1 if the file can't
 * be read.  Read from the file as PMD reads it (PMDL.ASM: 10 parts, each a stream of notes
 * and commands); doesn't need the driver.  For the GS music, which plays as the FM does. */
int  sh_pmd_song_loops(const sh_u8 *song, sh_u32 len);

#endif
