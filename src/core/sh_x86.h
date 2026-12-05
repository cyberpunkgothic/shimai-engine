/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: a small 8086 / 80186 interpreter, real mode, for running the games' own DOS
 * music driver (PMDIBM.COM, see sh_pmd.h and doc/music.md).  No 32-bit instructions, no FPU.
 *
 * Memory is the caller's: mem_size bytes from linear address 0 (reads beyond give 0xFF,
 * writes are dropped).  Port I/O and software interrupts go to the caller's functions; an
 * interrupt the caller doesn't take goes through the interrupt table in memory, as on a PC. */
#ifndef SH_X86_H
#define SH_X86_H

#include "sh_types.h"

enum { SH_AX, SH_CX, SH_DX, SH_BX, SH_SP, SH_BP, SH_SI, SH_DI };
enum { SH_ES, SH_CS, SH_SS, SH_DS };

#define SH_F_CF 0x0001
#define SH_F_PF 0x0004
#define SH_F_AF 0x0010
#define SH_F_ZF 0x0040
#define SH_F_SF 0x0080
#define SH_F_TF 0x0100
#define SH_F_IF 0x0200
#define SH_F_DF 0x0400
#define SH_F_OF 0x0800

typedef struct sh_x86 sh_x86;
struct sh_x86 {
    sh_u16 r[8];                   /* AX CX DX BX SP BP SI DI */
    sh_u16 s[4];                   /* ES CS SS DS */
    sh_u16 ip, flags;
    sh_u8 *mem;
    sh_u32 mem_size;
    void  *ctx;
    sh_u8  (*in)(void *ctx, sh_u16 port);
    void   (*out)(void *ctx, sh_u16 port, sh_u8 v);
    /* INT n: return 1 if handled (registers changed as the service does), 0 to go through
     * the interrupt table */
    int    (*intr)(void *ctx, sh_x86 *x, sh_u8 n);
    sh_u8  stop;                   /* set (by a callback or HLT) to end sh_x86_run */
    sh_u8  bad;                    /* an opcode it doesn't know was met (then stop) */
    sh_u32 count;                  /* instructions run, ever (the callbacks' clock) */
};

/* Run until stop is set or max instructions have run; returns the number run. */
long sh_x86_run(sh_x86 *x, long max);

/* Memory helpers (linear addresses) */
sh_u8  sh_x86_rb(const sh_x86 *x, sh_u32 a);
sh_u16 sh_x86_rw(const sh_x86 *x, sh_u32 a);
void   sh_x86_wb(sh_x86 *x, sh_u32 a, sh_u8 v);
void   sh_x86_ww(sh_x86 *x, sh_u32 a, sh_u16 v);
#define SH_LIN(seg, off) ((((sh_u32)(seg)) << 4) + (sh_u16)(off))

/* Push a word on the stack; enter an interrupt handler (flags, CS, IP pushed, IF and TF
 * cleared, CS:IP from the table), as the CPU does. */
void sh_x86_push(sh_x86 *x, sh_u16 v);
void sh_x86_int(sh_x86 *x, sh_u8 n);

#endif
