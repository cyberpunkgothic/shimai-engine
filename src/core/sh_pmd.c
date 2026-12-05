/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: PMDIBM run as it is.  See sh_pmd.h.
 *
 * The imitation PC: the interrupt table at 0 (every vector at an IRET), two stubs at
 * 0050:0000 (IRET, then HLT: a call from outside returns there and stops the interpreter), an
 * empty environment at segment 0x60, and the program's PSP at segment 0x100, the program at
 * 0100:0100 as DOS loads a .COM.  DOS is the few INT 21h functions an installing TSR uses. */
#include "sh_pmd.h"

#define STUB_SEG  0x0050
#define STUB_IRET 0x0000
#define STUB_HLT  0x0001
#define ENV_SEG   0x0060
#define PSP_SEG   0x0100
#define INSTALL_STEPS 20000000L
#define CALL_STEPS    2000000L
#define INSTR_PER_PIT 8

static void cpu_call(sh_pmd *p, sh_u8 vec)
{
    sh_x86 *x = &p->cpu;
    sh_x86_push(x, x->flags);
    sh_x86_push(x, STUB_SEG);
    sh_x86_push(x, STUB_HLT);
    x->flags &= (sh_u16)~(SH_F_IF | SH_F_TF);
    x->ip = sh_x86_rw(x, (sh_u32)vec * 4);
    x->s[SH_CS] = sh_x86_rw(x, (sh_u32)vec * 4 + 2);
    p->steps += sh_x86_run(x, CALL_STEPS);
}

/* A stack of its own for calls from outside, below the program's */
static void call_regs(sh_pmd *p)
{
    sh_x86 *x = &p->cpu;
    x->s[SH_SS] = PSP_SEG;
    x->r[SH_SP] = 0xFF00;
    x->flags = 0x0002;
}

static sh_u8 port_in(void *ctx, sh_u16 port)
{
    sh_pmd *p = (sh_pmd *)ctx;
    switch (port) {
    case 0x388: return p->opl_status;
    case 0x21:  return p->pic_mask;
    case 0x40:  return 0;
    }
    return 0xFF;
}

static void emit(sh_pmd *p, sh_u32 m)
{
    if (p->chip_render) p->chip_render(p->chip_ctx, p->out, m);
    else { sh_u32 i; for (i = 0; i < m; i++) p->out[i] = 0; }
    p->out += m;
    p->left -= m;
}

static void port_out(void *ctx, sh_u16 port, sh_u8 v)
{
    sh_pmd *p = (sh_pmd *)ctx;
    switch (port) {
    case 0x388: p->opl_addr = v; break;
    case 0x389:
        /* In the timer interrupt, the chip has played on while PMD worked (its own wait
         * loops between writes among it): the samples up to this write first, so that a
         * key-off and the key-on after it are both heard, as on a PC */
        if (p->left) {
            sh_u32 t = (p->cpu.count - p->irq_start) / INSTR_PER_PIT;
            while (t >= p->irq_clk + 24 && p->left) { emit(p, 1); p->irq_clk += 24; }
        }
        if (p->opl_addr == 4) {                  /* the timers, as detection needs them */
            if (v & 0x80) p->opl_status = 0;
            else {
                if ((v & 1) && !(v & 0x40)) p->opl_status |= 0xC0;
                if ((v & 2) && !(v & 0x20)) p->opl_status |= 0xA0;
            }
        }
        if (p->chip_write) p->chip_write(p->chip_ctx, p->opl_addr, v);
        break;
    case 0x43:
        if ((v >> 6) == 0 && (v & 0x30)) { p->pit_mode = (sh_u8)((v >> 4) & 3); p->pit_lsb = 1; }
        break;
    case 0x40:
        if (p->pit_mode == 1) { p->pit_reload = v; p->pit_new = 1; }
        else if (p->pit_mode == 2) { p->pit_reload = (sh_u16)(v << 8); p->pit_new = 1; }
        else if (p->pit_lsb) { p->pit_reload = (sh_u16)((p->pit_reload & 0xFF00) | v); p->pit_lsb = 0; }
        else { p->pit_reload = (sh_u16)((p->pit_reload & 0x00FF) | (v << 8)); p->pit_lsb = 1; p->pit_new = 1; }
        break;
    case 0x21: p->pic_mask = v; break;
    }
}

/* DOS, as far as an installing TSR needs it */
static int dos(void *ctx, sh_x86 *x, sh_u8 n)
{
    sh_pmd *p = (sh_pmd *)ctx;
    sh_u8 ah = (sh_u8)(x->r[SH_AX] >> 8), al = (sh_u8)x->r[SH_AX];
    if (n == 0x20) { x->stop = 1; return 1; }
    if (n != 0x21) return 0;
    x->flags &= (sh_u16)~SH_F_CF;
    switch (ah) {
    case 0x02: case 0x09: break;                     /* printing: nowhere to print */
    case 0x25:
        sh_x86_ww(x, (sh_u32)al * 4, x->r[SH_DX]);
        sh_x86_ww(x, (sh_u32)al * 4 + 2, x->s[SH_DS]);
        break;
    case 0x30: x->r[SH_AX] = 0x0005; x->r[SH_BX] = 0; x->r[SH_CX] = 0; break;
    case 0x31: p->installed = 1; x->stop = 1; break;
    case 0x35:
        x->r[SH_BX] = sh_x86_rw(x, (sh_u32)al * 4);
        x->s[SH_ES] = sh_x86_rw(x, (sh_u32)al * 4 + 2);
        break;
    case 0x49: case 0x4A: break;
    case 0x00: case 0x4C: x->stop = 1; break;
    default:
        p->unknown = ah;
        x->flags |= SH_F_CF;
        x->r[SH_AX] = 1;
        break;
    }
    return 1;
}

int sh_pmd_init(sh_pmd *p, sh_u8 *mem, const sh_u8 *com, sh_u32 len, const char *opts)
{
    sh_x86 *x = &p->cpu;
    sh_u32 i, psp = SH_LIN(PSP_SEG, 0);
    int k;
    void *cc = p->chip_ctx;
    void (*cw)(void *, sh_u8, sh_u8) = p->chip_write;
    void (*cr)(void *, sh_s16 *, sh_u32) = p->chip_render;
    sh_u8 *z = (sh_u8 *)p;
    for (i = 0; i < sizeof *p; i++) z[i] = 0;
    p->chip_ctx = cc; p->chip_write = cw; p->chip_render = cr;
    p->mem = mem;
    if (len + 0x100 > 0xF000ul) return SH_ERR_DATA;
    for (i = 0; i < SH_PMD_MEM; i++) mem[i] = 0;
    x->mem = mem; x->mem_size = SH_PMD_MEM;
    x->ctx = p; x->in = port_in; x->out = port_out; x->intr = dos;
    for (i = 0; i < 256; i++) {                      /* every vector at the IRET */
        sh_x86_ww(x, i * 4, STUB_IRET);
        sh_x86_ww(x, i * 4 + 2, STUB_SEG);
    }
    sh_x86_wb(x, SH_LIN(STUB_SEG, STUB_IRET), 0xCF);
    sh_x86_wb(x, SH_LIN(STUB_SEG, STUB_HLT), 0xF4);
    sh_x86_wb(x, psp, 0xCD); sh_x86_wb(x, psp + 1, 0x20);    /* the PSP: INT 20h */
    sh_x86_ww(x, psp + 2, (sh_u16)(SH_PMD_MEM >> 4));          /* the top of memory */
    sh_x86_ww(x, psp + 0x2C, ENV_SEG);
    for (k = 0; opts && opts[k] && k < 126; k++) sh_x86_wb(x, psp + 0x81 + k, (sh_u8)opts[k]);
    sh_x86_wb(x, psp + 0x80, (sh_u8)k);
    sh_x86_wb(x, psp + 0x81 + k, 0x0D);
    for (i = 0; i < len; i++) sh_x86_wb(x, psp + 0x100 + i, com[i]);
    for (k = 0; k < 4; k++) x->s[k] = PSP_SEG;
    x->r[SH_SP] = 0xFFFE;
    sh_x86_ww(x, SH_LIN(PSP_SEG, 0xFFFE), 0);        /* RET goes to the PSP's INT 20h */
    x->ip = 0x100;
    x->flags = 0x0202;
    p->pit_reload = 0;
    /* It times a delay loop against the timer interrupt (0x20F5: the timer at 10 kHz, the
     * interrupts counted over 100000 LOOPs) to space its writes to the chip, so the timer runs
     * here too, at a CPU's speed of INSTR_PER_PIT instructions a timer clock (a fast 486). The
     * delays it settles on change nothing heard: every write lands on its sample either way. */
    {
        sh_u32 left = 65536ul * INSTR_PER_PIT;
        while (!x->stop && p->steps < INSTALL_STEPS) {
            long n = sh_x86_run(x, left < 256 ? (long)left : 256);
            p->steps += n;
            left = (sh_u32)n >= left ? 0 : left - (sh_u32)n;
            if (p->pit_new) {
                p->pit_new = 0;
                left = (sh_u32)(p->pit_reload ? p->pit_reload : 65536ul) * INSTR_PER_PIT;
            }
            if (!left) {
                if ((x->flags & SH_F_IF) && !(p->pic_mask & 1)) sh_x86_int(x, 8);
                left = (sh_u32)(p->pit_reload ? p->pit_reload : 65536ul) * INSTR_PER_PIT;
            }
        }
    }
    return p->installed && !x->bad ? SH_OK : SH_ERR_DATA;
}

int sh_pmd_play(sh_pmd *p, const sh_u8 *song, sh_u32 len)
{
    sh_x86 *x = &p->cpu;
    sh_u32 a, i;
    if (!p->installed) return SH_ERR_DATA;
    call_regs(p);
    x->r[SH_AX] = 0x0600;                            /* the music buffer: DS:DX */
    cpu_call(p, 0x60);
    a = SH_LIN(x->s[SH_DS], x->r[SH_DX]);
    for (i = 0; i < len; i++) sh_x86_wb(x, a + i, song[i]);
    call_regs(p);
    x->r[SH_AX] = 0x0000;
    cpu_call(p, 0x60);
    return SH_OK;
}

void sh_pmd_stop(sh_pmd *p)
{
    if (!p->installed) return;
    call_regs(p);
    p->cpu.r[SH_AX] = 0x0100;
    cpu_call(p, 0x60);
}

void sh_pmd_fade(sh_pmd *p, int speed)
{
    if (!p->installed) return;
    call_regs(p);
    p->cpu.r[SH_AX] = (sh_u16)(0x0200 | (speed & 0xFF));
    cpu_call(p, 0x60);
}

/* IRQ 0 (INT 8), if PMD has it unmasked */
static void timer_irq(sh_pmd *p)
{
    p->irq_clk = 0;
    if (!p->installed || (p->pic_mask & 1)) return;
    call_regs(p);
    p->irq_start = p->cpu.count;
    cpu_call(p, 8);
}

void sh_pmd_render(sh_pmd *p, sh_s16 *out, sh_u32 n)
{
    p->out = out;
    p->left = n;
    while (p->left) {
        sh_u32 m;
        if (p->frac < 24) {
            timer_irq(p);
            p->frac += (sh_s32)(p->pit_reload ? p->pit_reload : 65536ul) - (sh_s32)p->irq_clk;
            continue;
        }
        m = (sh_u32)p->frac / 24;
        if (m > p->left) m = p->left;
        emit(p, m);
        p->frac -= (sh_s32)(m * 24);
    }
    p->left = 0;
}

/* ---- whether a song loops (sh_pmd_song_loops) ----
 * PMD's commands are bytes 0xB5-0xFF, each followed by its operands (PMDL.ASM's cmdtbl and
 * handlers); this is how many.  0xFC (tempo) and 0xC0 take one more when their first is 251
 * or more / 2 or more.  Notes (0x00-0x7F) take a length byte; 0x80 ends the part; 0xF6 is
 * "L", the loop point.  0 = not a command of PMDIBM 4.6a. */
static const sh_u8 cmd_len[0x100 - 0xB5] = {
    /* B5 */ 3, 2, 2, 3, 2, 2, 2, 2, 3, 2, 5,
    /* C0 */ 2, 1, 2, 3, 2, 2, 7, 4, 4, 2, 2, 2, 2, 6, 7, 2,
    /* D0 */ 2, 2, 2, 2, 2, 3, 3, 2, 2, 2, 4, 2, 2, 2, 2, 2,
    /* E0 */ 2, 2, 2, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3,
    /* F0 */ 5, 2, 5, 1, 1, 2, 1, 3, 5, 3, 3, 1, 2, 2, 2, 2
};

int sh_pmd_song_loops(const sh_u8 *song, sh_u32 len)
{
    int part, loops = 0;
    if (!song || len < 1 + 2 * 10) return -1;
    for (part = 0; part < 10; part++) {
        sh_u32 i = 1 + (sh_u32)(song[1 + 2 * part] | (song[2 + 2 * part] << 8));
        if (i >= len || song[i] == 0x80) continue;           /* an empty part */
        for (;;) {
            sh_u8 c;
            if (i >= len) return -1;
            c = song[i];
            if (c == 0x80) break;
            if (c < 0x80) { i += 2; continue; }               /* a note and its length */
            if (c < 0xB5 || !cmd_len[c - 0xB5]) return -1;
            if (c == 0xF6) loops = 1;
            i += cmd_len[c - 0xB5];
            if ((c == 0xFC && i - 1 < len && song[i - 1] >= 251) ||
                (c == 0xC0 && i - 1 < len && song[i - 1] >= 2)) i++;
        }
    }
    return loops;
}
