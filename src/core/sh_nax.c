/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: NAX run as it is.  See sh_nax.h.
 *
 * The imitation PC-98: the interrupt table at 0 (every vector at an IRET), two stubs at
 * 0050:0000 (IRET, then HLT: a call from outside returns there and stops the interpreter), a
 * small environment at segment 0x60, and the program's PSP at segment 0x100, the program at
 * 0100:0100 as DOS loads a .COM.  The board: the chip at ports 188h / 18Ah (and 18Ch / 18Eh,
 * the YM2608's second half); the interrupt controllers' masks (02h, 0Ah), which NAX stops
 * a song with; the I/O wait port
 * (5Fh).  DOS: the few INT 21h functions an installing TSR that reads files uses.
 *
 * Time: the chip plays on while NAX works.  Inside any call (its timer interrupt, the
 * game's calls, installing) the interpreter's count is its clock, at INSTR_PER_FRAME
 * instructions a frame (4 a microsecond: a 386 PC-98 of the time), each port access
 * IO_INSTR more (1 us on the C-bus) and each I/O wait (port 5Fh) WAIT_INSTR more (0.6 us);
 * before each access to the chip the frames due are made.  So the chip's busy
 * flag, which NAX waits on before every write, clears as on the board, and the writes of one
 * interrupt fall where they would.  Frames made outside sh_nax_render are kept for it. */
#include "sh_nax.h"

#define STUB_SEG  0x0050
#define STUB_IRET 0x0000
#define STUB_HLT  0x0001
#define ENV_SEG   0x0060
#define PSP_SEG   0x0100
#define NAME_SEG  0x1F00            /* where the song's name is put for AH=0Ah */
#define INSTALL_STEPS 20000000L
#define CALL_STEPS    4000000L
#define INSTR_PER_FRAME 72          /* a frame is 18.03 us */
#define IO_INSTR        4
#define WAIT_INSTR      2

/* one frame of the chip, to out (in sh_nax_render), else kept */
static void frame(sh_nax *n)
{
    sh_s16 dump[2];
    int before = n->chip_irq(n->ctx);
    if (n->left) { n->chip_render(n->ctx, n->out, 1); n->out += 2; n->left--; }
    else if (n->npend < SH_NAX_PENDING) { n->chip_render(n->ctx, n->pend + 2 * n->npend, 1); n->npend++; }
    else n->chip_render(n->ctx, dump, 1);
    if (!before && n->chip_irq(n->ctx)) n->rise = 1;    /* answered once the call is over */
}

/* the frames due by now in a call */
static void catch_up(sh_nax *n)
{
    sh_u32 due;
    if (!n->in_call) return;
    due = (n->cpu.count - n->call_start + n->waits) / INSTR_PER_FRAME;
    while (n->call_frames < due) { frame(n); n->call_frames++; }
}

static int board(const sh_nax *n, sh_u16 port)
{
    switch (port) {
    case 0x188: return 0;
    case 0x18A: return 1;
    case 0x18C: return n->opna ? 2 : -1;
    case 0x18E: return n->opna ? 3 : -1;
    }
    return -1;
}

static sh_u8 port_in(void *ctx, sh_u16 port)
{
    sh_nax *n = (sh_nax *)ctx;
    int b = board(n, port);
    n->waits += IO_INSTR;
    if (b >= 0) { catch_up(n); return n->chip_read(n->ctx, b); }
    if (port == 0x02) return n->imr[0];
    if (port == 0x0A) return n->imr[1];
    return 0xFF;                    /* no other board, no 86 ID (A460h) */
}

static void port_out(void *ctx, sh_u16 port, sh_u8 v)
{
    sh_nax *n = (sh_nax *)ctx;
    int b = board(n, port);
    n->waits += IO_INSTR;
    if (b >= 0) { catch_up(n); n->chip_write(n->ctx, b, v); return; }
    if (port == 0x02) n->imr[0] = v;
    if (port == 0x0A) n->imr[1] = v;
    if (port == 0x5F) n->waits += WAIT_INSTR;
}

/* NAX's interrupt is masked (its stop, NAX 4.06's 0x7B2, sets the bit; a song's start clears
 * it).  As on the PC-98's 8259s, a request made while masked waits until it is unmasked. */
static int masked(const sh_nax *n)
{
    sh_u8 v = n->vector;
    if (v >= 0x08 && v <= 0x0F) return n->imr[0] >> (v - 0x08) & 1;
    if (v >= 0x10 && v <= 0x17) return n->imr[1] >> (v - 0x10) & 1;
    return 0;
}

static void str_at(const sh_nax *n, sh_u32 a, char *o, int max)
{
    int i;
    for (i = 0; i < max - 1 && a + (sh_u32)i < SH_NAX_MEM && n->mem[a + i]; i++) o[i] = (char)n->mem[a + i];
    o[i] = 0;
}

/* DOS, as far as an installing TSR that reads its files needs it.  The current drive and
 * folder are C:\ (NAX looks for TONES.DTA there); a file is the game's, by its name. */
static int dos(void *ctx, sh_x86 *x, sh_u8 no)
{
    sh_nax *n = (sh_nax *)ctx;
    sh_u8 ah = (sh_u8)(x->r[SH_AX] >> 8), al = (sh_u8)x->r[SH_AX];
    if (no == 0x20) { x->stop = 1; return 1; }
    if (no != 0x21) return 0;
    x->flags &= (sh_u16)~SH_F_CF;
    switch (ah) {
    case 0x02: case 0x09: break;                     /* printing: nowhere to print */
    case 0x19: x->r[SH_AX] = (sh_u16)((x->r[SH_AX] & 0xFF00) | 2); break;
    case 0x25:
        sh_x86_ww(x, (sh_u32)al * 4, x->r[SH_DX]);
        sh_x86_ww(x, (sh_u32)al * 4 + 2, x->s[SH_DS]);
        break;
    case 0x30: x->r[SH_AX] = 0x0005; x->r[SH_BX] = 0; x->r[SH_CX] = 0; break;
    case 0x31: n->installed = 1; x->stop = 1; break;
    case 0x35:
        x->r[SH_BX] = sh_x86_rw(x, (sh_u32)al * 4);
        x->s[SH_ES] = sh_x86_rw(x, (sh_u32)al * 4 + 2);
        break;
    case 0x3D: {
        char nm[80];
        const char *b;
        int h, i;
        str_at(n, SH_LIN(x->s[SH_DS], x->r[SH_DX]), nm, sizeof nm);
        for (b = nm, i = 0; nm[i]; i++) if (nm[i] == '\\' || nm[i] == ':') b = nm + i + 1;
        for (h = 0; h < SH_NAX_FILES && n->fh[h].d; h++) ;
        if (h == SH_NAX_FILES || !n->file || n->file(n->ctx, b, &n->fh[h].d, &n->fh[h].len) != SH_OK) {
            if (h < SH_NAX_FILES) n->fh[h].d = 0;
            x->flags |= SH_F_CF; x->r[SH_AX] = 2;
            break;
        }
        n->fh[h].pos = 0;
        x->r[SH_AX] = (sh_u16)(5 + h);
        break;
    }
    case 0x3E: case 0x3F: case 0x42: {
        int h = x->r[SH_BX] - 5;
        if (h < 0 || h >= SH_NAX_FILES || !n->fh[h].d) { x->flags |= SH_F_CF; x->r[SH_AX] = 6; break; }
        if (ah == 0x3E) n->fh[h].d = 0;
        else if (ah == 0x3F) {
            sh_u32 a = SH_LIN(x->s[SH_DS], x->r[SH_DX]), k = x->r[SH_CX], i;
            if (k > n->fh[h].len - n->fh[h].pos) k = n->fh[h].len - n->fh[h].pos;
            for (i = 0; i < k; i++) sh_x86_wb(x, a + i, n->fh[h].d[n->fh[h].pos + i]);
            n->fh[h].pos += k;
            x->r[SH_AX] = (sh_u16)k;
        } else {
            sh_s32 o = (sh_s32)(((sh_u32)x->r[SH_CX] << 16) | x->r[SH_DX]);
            if (al == 1) o += (sh_s32)n->fh[h].pos;
            else if (al == 2) o += (sh_s32)n->fh[h].len;
            if (o < 0) o = 0;
            n->fh[h].pos = (sh_u32)o > n->fh[h].len ? n->fh[h].len : (sh_u32)o;
            x->r[SH_AX] = (sh_u16)n->fh[h].pos;
            x->r[SH_DX] = (sh_u16)(n->fh[h].pos >> 16);
        }
        break;
    }
    case 0x47: sh_x86_wb(x, SH_LIN(x->s[SH_DS], x->r[SH_SI]), 0); break;
    case 0x49: case 0x4A: break;
    case 0x00: case 0x4C: x->stop = 1; break;
    default:
        n->unknown = ah;
        x->flags |= SH_F_CF;
        x->r[SH_AX] = 1;
        break;
    }
    return 1;
}

/* a call into NAX (INT vec) from outside: its own stack, below the program's; the chip's
 * time runs with it */
static void cpu_call(sh_nax *n, sh_u8 vec)
{
    sh_x86 *x = &n->cpu;
    x->s[SH_SS] = PSP_SEG;
    x->r[SH_SP] = 0xFF00;
    x->stop = 0;
    sh_x86_push(x, 0x0002);
    sh_x86_push(x, STUB_SEG);
    sh_x86_push(x, STUB_HLT);
    x->flags = 0x0002;
    x->ip = sh_x86_rw(x, (sh_u32)vec * 4);
    x->s[SH_CS] = sh_x86_rw(x, (sh_u32)vec * 4 + 2);
    n->in_call = 1;
    n->call_start = x->count;
    n->call_frames = 0;
    n->waits = 0;
    n->steps += sh_x86_run(x, CALL_STEPS);
    catch_up(n);
    n->in_call = 0;
}

int sh_nax_init(sh_nax *n, sh_u8 *mem, const sh_u8 *com, sh_u32 len, const char *opts)
{
    sh_x86 *x = &n->cpu;
    sh_u32 i, psp = SH_LIN(PSP_SEG, 0);
    int k;
    static const char env[] = "PATH=C:\\\0\0\1\0C:\\NAX.COM";
    n->mem = mem;
    n->installed = 0; n->vector = 0; n->unknown = 0; n->npend = 0; n->left = 0; n->steps = 0;
    n->rise = 0; n->in_call = 0;
    n->imr[0] = n->imr[1] = 0;                       /* NAX sets its own line's bit */
    for (k = 0; k < SH_NAX_FILES; k++) n->fh[k].d = 0;
    if (len + 0x100 > 0xF000ul) return SH_ERR_DATA;
    for (i = 0; i < SH_NAX_MEM; i++) mem[i] = 0;
    x->mem = mem; x->mem_size = SH_NAX_MEM;
    x->ctx = n; x->in = port_in; x->out = port_out; x->intr = dos;
    for (i = 0; i < 256; i++) {                      /* every vector at the IRET */
        sh_x86_ww(x, i * 4, STUB_IRET);
        sh_x86_ww(x, i * 4 + 2, STUB_SEG);
    }
    sh_x86_wb(x, SH_LIN(STUB_SEG, STUB_IRET), 0xCF);
    sh_x86_wb(x, SH_LIN(STUB_SEG, STUB_HLT), 0xF4);
    for (i = 0; i < sizeof env; i++) sh_x86_wb(x, SH_LIN(ENV_SEG, 0) + i, (sh_u8)env[i]);
    sh_x86_wb(x, psp, 0xCD); sh_x86_wb(x, psp + 1, 0x20);    /* the PSP: INT 20h */
    sh_x86_ww(x, psp + 2, (sh_u16)(SH_NAX_MEM >> 4));          /* the top of memory */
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
    x->stop = 0;
    n->in_call = 1;                                  /* the chip's time runs while it installs */
    n->call_start = x->count;
    n->call_frames = 0;
    n->waits = 0;
    n->steps = sh_x86_run(x, INSTALL_STEPS);
    n->in_call = 0;
    n->npend = 0;                                    /* (nothing to hear yet) */
    /* its timer interrupt: the board's line (INT0, 3, 41, 42, 5, 6: vectors 0Bh, 10h-17h),
     * whichever NAX took */
    for (k = 0x0B; k <= 0x17; k++)
        if ((k == 0x0B || k >= 0x10) && sh_x86_rw(x, (sh_u32)k * 4 + 2) == PSP_SEG) { n->vector = (sh_u8)k; break; }
    return n->installed && n->vector && !x->bad ? SH_OK : SH_ERR_DATA;
}

int sh_nax_play(sh_nax *n, const char *name)
{
    sh_x86 *x = &n->cpu;
    int i;
    if (!n->installed) return SH_ERR_DATA;
    for (i = 0; name[i] && i < 63; i++) sh_x86_wb(x, SH_LIN(NAME_SEG, i), (sh_u8)name[i]);
    sh_x86_wb(x, SH_LIN(NAME_SEG, i), 0);
    x->r[SH_AX] = 0x0A00;
    x->s[SH_DS] = NAME_SEG;
    x->r[SH_DX] = 0;
    cpu_call(n, 0x60);
    return SH_OK;
}

void sh_nax_fade(sh_nax *n)
{
    if (!n->installed) return;
    n->cpu.r[SH_AX] = 0x0300;
    cpu_call(n, 0x60);
}

void sh_nax_stop(sh_nax *n)
{
    if (!n->installed) return;
    n->cpu.r[SH_AX] = 0x0100;
    cpu_call(n, 0x60);
}

void sh_nax_render(sh_nax *n, sh_s16 *out, sh_u32 frames)
{
    sh_u32 m, i;
    n->out = out;
    n->left = frames;
    m = n->npend < frames ? n->npend : frames;       /* first what was made since */
    for (i = 0; i < 2 * m; i++) out[i] = n->pend[i];
    for (i = 2 * m; i < 2 * n->npend; i++) n->pend[i - 2 * m] = n->pend[i];
    n->npend -= m;
    n->out += 2 * m;
    n->left -= m;
    while (n->left) {
        int before = n->chip_irq(n->ctx);
        if (n->rise && n->installed && !masked(n)) { n->rise = 0; cpu_call(n, n->vector); continue; }
        m = n->chip_render(n->ctx, n->out, n->left);
        n->out += 2 * m;
        n->left -= m;
        if (!before && n->chip_irq(n->ctx)) n->rise = 1;
    }
    n->left = 0;
}
