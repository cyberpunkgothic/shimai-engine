/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: a small 8086 / 80186 interpreter.  See sh_x86.h. */
#include "sh_x86.h"

#define CF SH_F_CF
#define PF SH_F_PF
#define AF SH_F_AF
#define ZF SH_F_ZF
#define SF SH_F_SF
#define TF SH_F_TF
#define IF SH_F_IF
#define DF SH_F_DF
#define OF SH_F_OF

/* ---- memory ---- */

sh_u8 sh_x86_rb(const sh_x86 *x, sh_u32 a)
{
    a &= 0xFFFFFul;
    return a < x->mem_size ? x->mem[a] : 0xFF;
}

sh_u16 sh_x86_rw(const sh_x86 *x, sh_u32 a)
{
    return (sh_u16)(sh_x86_rb(x, a) | ((sh_u16)sh_x86_rb(x, a + 1) << 8));
}

void sh_x86_wb(sh_x86 *x, sh_u32 a, sh_u8 v)
{
    a &= 0xFFFFFul;
    if (a < x->mem_size) x->mem[a] = v;
}

void sh_x86_ww(sh_x86 *x, sh_u32 a, sh_u16 v)
{
    sh_x86_wb(x, a, (sh_u8)v);
    sh_x86_wb(x, a + 1, (sh_u8)(v >> 8));
}

/* ---- the state of one instruction ---- */

typedef struct {
    sh_x86 *x;
    int     seg;                   /* segment override, or -1 */
    int     rep;                   /* 0, 0xF2, or 0xF3 */
    /* ModRM */
    int     mod, reg, rm;
    sh_u32  ea;                    /* linear address of a memory operand */
} op;

static sh_u8 fetch8(sh_x86 *x)
{
    sh_u8 v = sh_x86_rb(x, SH_LIN(x->s[SH_CS], x->ip));
    x->ip = (sh_u16)(x->ip + 1);
    return v;
}

static sh_u16 fetch16(sh_x86 *x)
{
    sh_u16 v = sh_x86_rw(x, SH_LIN(x->s[SH_CS], x->ip));
    x->ip = (sh_u16)(x->ip + 2);
    return v;
}

void sh_x86_push(sh_x86 *x, sh_u16 v)
{
    x->r[SH_SP] = (sh_u16)(x->r[SH_SP] - 2);
    sh_x86_ww(x, SH_LIN(x->s[SH_SS], x->r[SH_SP]), v);
}

static sh_u16 pop(sh_x86 *x)
{
    sh_u16 v = sh_x86_rw(x, SH_LIN(x->s[SH_SS], x->r[SH_SP]));
    x->r[SH_SP] = (sh_u16)(x->r[SH_SP] + 2);
    return v;
}

void sh_x86_int(sh_x86 *x, sh_u8 n)
{
    sh_x86_push(x, x->flags);
    sh_x86_push(x, x->s[SH_CS]);
    sh_x86_push(x, x->ip);
    x->flags &= (sh_u16)~(IF | TF);
    x->ip = sh_x86_rw(x, (sh_u32)n * 4);
    x->s[SH_CS] = sh_x86_rw(x, (sh_u32)n * 4 + 2);
}

static void do_int(sh_x86 *x, sh_u8 n)
{
    if (x->intr && x->intr(x->ctx, x, n)) return;
    sh_x86_int(x, n);
}

/* 8-bit registers: AL CL DL BL AH CH DH BH */
static sh_u8 get_r8(const sh_x86 *x, int r)
{
    return r < 4 ? (sh_u8)x->r[r] : (sh_u8)(x->r[r - 4] >> 8);
}

static void set_r8(sh_x86 *x, int r, sh_u8 v)
{
    if (r < 4) x->r[r] = (sh_u16)((x->r[r] & 0xFF00) | v);
    else x->r[r - 4] = (sh_u16)((x->r[r - 4] & 0x00FF) | ((sh_u16)v << 8));
}

static void modrm(op *o)
{
    sh_x86 *x = o->x;
    sh_u8 m = fetch8(x);
    sh_u16 off = 0;
    int def = SH_DS;
    o->mod = m >> 6; o->reg = (m >> 3) & 7; o->rm = m & 7;
    if (o->mod == 3) return;
    switch (o->rm) {
    case 0: off = (sh_u16)(x->r[SH_BX] + x->r[SH_SI]); break;
    case 1: off = (sh_u16)(x->r[SH_BX] + x->r[SH_DI]); break;
    case 2: off = (sh_u16)(x->r[SH_BP] + x->r[SH_SI]); def = SH_SS; break;
    case 3: off = (sh_u16)(x->r[SH_BP] + x->r[SH_DI]); def = SH_SS; break;
    case 4: off = x->r[SH_SI]; break;
    case 5: off = x->r[SH_DI]; break;
    case 6:
        if (o->mod == 0) off = fetch16(x);
        else { off = x->r[SH_BP]; def = SH_SS; }
        break;
    case 7: off = x->r[SH_BX]; break;
    }
    if (o->mod == 1) off = (sh_u16)(off + (sh_u16)(sh_s16)(sh_s8)fetch8(x));
    else if (o->mod == 2) off = (sh_u16)(off + fetch16(x));
    o->ea = SH_LIN(x->s[o->seg >= 0 ? o->seg : def], off);
}

static sh_u8 rm8(op *o)
{
    return o->mod == 3 ? get_r8(o->x, o->rm) : sh_x86_rb(o->x, o->ea);
}

static sh_u16 rm16(op *o)
{
    return o->mod == 3 ? o->x->r[o->rm] : sh_x86_rw(o->x, o->ea);
}

static void set_rm8(op *o, sh_u8 v)
{
    if (o->mod == 3) set_r8(o->x, o->rm, v);
    else sh_x86_wb(o->x, o->ea, v);
}

static void set_rm16(op *o, sh_u16 v)
{
    if (o->mod == 3) o->x->r[o->rm] = v;
    else sh_x86_ww(o->x, o->ea, v);
}

/* ---- flags ---- */

static int parity(sh_u8 v)
{
    v ^= (sh_u8)(v >> 4); v ^= (sh_u8)(v >> 2); v ^= (sh_u8)(v >> 1);
    return !(v & 1);
}

static void szp(sh_x86 *x, sh_u32 v, int w)
{
    sh_u32 m = w ? 0xFFFFul : 0xFFul;
    x->flags &= (sh_u16)~(ZF | SF | PF);
    if (!(v & m)) x->flags |= ZF;
    if (v & (w ? 0x8000ul : 0x80ul)) x->flags |= SF;
    if (parity((sh_u8)v)) x->flags |= PF;
}

static void setf(sh_x86 *x, sh_u16 f, int on)
{
    if (on) x->flags |= f; else x->flags &= (sh_u16)~f;
}

/* the eight ALU operations (ADD OR ADC SBB AND SUB XOR CMP); returns the result */
static sh_u32 alu(sh_x86 *x, int k, sh_u32 a, sh_u32 b, int w)
{
    sh_u32 m = w ? 0xFFFFul : 0xFFul, sign = w ? 0x8000ul : 0x80ul, r, c;
    a &= m; b &= m;
    switch (k) {
    case 0: case 2:                                  /* ADD, ADC */
        c = (k == 2 && (x->flags & CF)) ? 1 : 0;
        r = a + b + c;
        setf(x, CF, r > m);
        setf(x, OF, ((a ^ r) & (b ^ r) & sign) != 0);
        setf(x, AF, ((a ^ b ^ r) & 0x10) != 0);
        break;
    case 3: case 5: case 7:                          /* SBB, SUB, CMP */
        c = (k == 3 && (x->flags & CF)) ? 1 : 0;
        r = a - b - c;
        setf(x, CF, b + c > a);
        setf(x, OF, ((a ^ b) & (a ^ r) & sign) != 0);
        setf(x, AF, ((a ^ b ^ r) & 0x10) != 0);
        break;
    case 1: r = a | b; x->flags &= (sh_u16)~(CF | OF | AF); break;
    case 4: r = a & b; x->flags &= (sh_u16)~(CF | OF | AF); break;
    default: r = a ^ b; x->flags &= (sh_u16)~(CF | OF | AF); break;
    }
    r &= m;
    szp(x, r, w);
    return r;
}

static sh_u32 incdec(sh_x86 *x, sh_u32 a, int dec, int w)
{
    sh_u16 cf = (sh_u16)(x->flags & CF);
    sh_u32 r = alu(x, dec ? 5 : 0, a, 1, w);
    x->flags = (sh_u16)((x->flags & ~CF) | cf);
    return r;
}

/* shifts and rotates: ROL ROR RCL RCR SHL SHR SAL SAR, by n */
static sh_u32 shift(sh_x86 *x, int k, sh_u32 a, int n, int w)
{
    sh_u32 m = w ? 0xFFFFul : 0xFFul, sign = w ? 0x8000ul : 0x80ul;
    int bits = w ? 16 : 8, i;
    n &= 0x1F;                                       /* the 186 masks the count */
    a &= m;
    if (!n) return a;
    for (i = 0; i < n; i++) {
        sh_u32 c;
        switch (k) {
        case 0: c = (a & sign) ? 1 : 0; a = ((a << 1) | c) & m; setf(x, CF, c != 0); break;
        case 1: c = a & 1; a = (a >> 1) | (c ? sign : 0); setf(x, CF, c != 0); break;
        case 2: c = (a & sign) ? 1 : 0; a = ((a << 1) | ((x->flags & CF) ? 1 : 0)) & m; setf(x, CF, c != 0); break;
        case 3: c = a & 1; a = (a >> 1) | ((x->flags & CF) ? sign : 0); setf(x, CF, c != 0); break;
        case 4: case 6: setf(x, CF, (a & sign) != 0); a = (a << 1) & m; break;
        case 5: setf(x, CF, (a & 1) != 0); a >>= 1; break;
        default: setf(x, CF, (a & 1) != 0); a = (a >> 1) | (a & sign); break;
        }
    }
    (void)bits;
    switch (k) {
    case 0: case 2: setf(x, OF, (((a & sign) != 0) ^ ((x->flags & CF) != 0)) != 0); break;
    case 1: case 3: setf(x, OF, ((a ^ (a << 1)) & sign) != 0); break;
    case 4: case 6: setf(x, OF, (((a & sign) != 0) ^ ((x->flags & CF) != 0)) != 0); szp(x, a, w); break;
    case 5: setf(x, OF, n == 1 && ((a << 1) & sign)); szp(x, a, w); break;
    default: setf(x, OF, 0); szp(x, a, w); break;
    }
    return a;
}

static int cond(const sh_x86 *x, int c)
{
    sh_u16 f = x->flags;
    int r;
    switch (c >> 1) {
    case 0: r = (f & OF) != 0; break;
    case 1: r = (f & CF) != 0; break;
    case 2: r = (f & ZF) != 0; break;
    case 3: r = (f & (CF | ZF)) != 0; break;
    case 4: r = (f & SF) != 0; break;
    case 5: r = (f & PF) != 0; break;
    case 6: r = ((f & SF) != 0) != ((f & OF) != 0); break;
    default: r = (f & ZF) || (((f & SF) != 0) != ((f & OF) != 0)); break;
    }
    return (c & 1) ? !r : r;
}

/* ---- string instructions ---- */

static sh_u32 src_si(op *o)
{
    return SH_LIN(o->x->s[o->seg >= 0 ? o->seg : SH_DS], o->x->r[SH_SI]);
}

static sh_u32 dst_di(op *o)
{
    return SH_LIN(o->x->s[SH_ES], o->x->r[SH_DI]);
}

static void step_si_di(sh_x86 *x, int si, int di, int size)
{
    sh_u16 d = (sh_u16)((x->flags & DF) ? -size : size);
    if (si) x->r[SH_SI] = (sh_u16)(x->r[SH_SI] + d);
    if (di) x->r[SH_DI] = (sh_u16)(x->r[SH_DI] + d);
}

/* One string operation b (0xA4..0xAF, 0x6C..0x6F), repeated by its prefix */
static void string_op(op *o, sh_u8 b)
{
    sh_x86 *x = o->x;
    int w = b & 1;
    for (;;) {
        if (o->rep && x->r[SH_CX] == 0) return;
        switch (b) {
        case 0xA4: sh_x86_wb(x, dst_di(o), sh_x86_rb(x, src_si(o))); step_si_di(x, 1, 1, 1); break;
        case 0xA5: sh_x86_ww(x, dst_di(o), sh_x86_rw(x, src_si(o))); step_si_di(x, 1, 1, 2); break;
        case 0xA6: alu(x, 7, sh_x86_rb(x, src_si(o)), sh_x86_rb(x, dst_di(o)), 0); step_si_di(x, 1, 1, 1); break;
        case 0xA7: alu(x, 7, sh_x86_rw(x, src_si(o)), sh_x86_rw(x, dst_di(o)), 1); step_si_di(x, 1, 1, 2); break;
        case 0xAA: sh_x86_wb(x, dst_di(o), (sh_u8)x->r[SH_AX]); step_si_di(x, 0, 1, 1); break;
        case 0xAB: sh_x86_ww(x, dst_di(o), x->r[SH_AX]); step_si_di(x, 0, 1, 2); break;
        case 0xAC: set_r8(x, 0, sh_x86_rb(x, src_si(o))); step_si_di(x, 1, 0, 1); break;
        case 0xAD: x->r[SH_AX] = sh_x86_rw(x, src_si(o)); step_si_di(x, 1, 0, 2); break;
        case 0xAE: alu(x, 7, (sh_u8)x->r[SH_AX], sh_x86_rb(x, dst_di(o)), 0); step_si_di(x, 0, 1, 1); break;
        case 0xAF: alu(x, 7, x->r[SH_AX], sh_x86_rw(x, dst_di(o)), 1); step_si_di(x, 0, 1, 2); break;
        case 0x6C: sh_x86_wb(x, dst_di(o), x->in ? x->in(x->ctx, x->r[SH_DX]) : 0xFF); step_si_di(x, 0, 1, 1); break;
        case 0x6D:
            sh_x86_wb(x, dst_di(o), x->in ? x->in(x->ctx, x->r[SH_DX]) : 0xFF);
            sh_x86_wb(x, dst_di(o) + 1, x->in ? x->in(x->ctx, (sh_u16)(x->r[SH_DX] + 1)) : 0xFF);
            step_si_di(x, 0, 1, 2);
            break;
        case 0x6E: if (x->out) x->out(x->ctx, x->r[SH_DX], sh_x86_rb(x, src_si(o))); step_si_di(x, 1, 0, 1); break;
        default:
            if (x->out) {
                x->out(x->ctx, x->r[SH_DX], sh_x86_rb(x, src_si(o)));
                x->out(x->ctx, (sh_u16)(x->r[SH_DX] + 1), sh_x86_rb(x, src_si(o) + 1));
            }
            step_si_di(x, 1, 0, 2);
            break;
        }
        (void)w;
        if (!o->rep) return;
        x->r[SH_CX]--;
        if (b == 0xA6 || b == 0xA7 || b == 0xAE || b == 0xAF) {
            if (o->rep == 0xF3 && !(x->flags & ZF)) return;
            if (o->rep == 0xF2 && (x->flags & ZF)) return;
        }
    }
}

/* ---- multiply and divide (group 3) ---- */

static void muldiv(op *o, int k, int w)
{
    sh_x86 *x = o->x;
    if (!w) {
        sh_u8 v = rm8(o);
        sh_u16 ax = x->r[SH_AX];
        switch (k) {
        case 4: { sh_u16 r = (sh_u16)((sh_u16)(sh_u8)ax * v); x->r[SH_AX] = r; setf(x, CF | OF, (r >> 8) != 0); break; }
        case 5: { sh_s16 r = (sh_s16)((sh_s16)(sh_s8)(sh_u8)ax * (sh_s8)v); x->r[SH_AX] = (sh_u16)r;
                  setf(x, CF | OF, r != (sh_s8)r); break; }
        case 6:
            if (!v || ax / v > 0xFF) { do_int(x, 0); return; }
            x->r[SH_AX] = (sh_u16)(((ax % v) << 8) | (ax / v));
            break;
        default: {
            sh_s16 a = (sh_s16)ax, q, rm;
            if (!v) { do_int(x, 0); return; }
            q = (sh_s16)(a / (sh_s8)v); rm = (sh_s16)(a % (sh_s8)v);
            if (q > 127 || q < -128) { do_int(x, 0); return; }
            x->r[SH_AX] = (sh_u16)(((sh_u16)(sh_u8)rm << 8) | (sh_u8)q);
        }
        }
    } else {
        sh_u16 v = rm16(o);
        switch (k) {
        case 4: { sh_u32 r = (sh_u32)x->r[SH_AX] * v; x->r[SH_AX] = (sh_u16)r; x->r[SH_DX] = (sh_u16)(r >> 16);
                  setf(x, CF | OF, x->r[SH_DX] != 0); break; }
        case 5: { sh_s32 r = (sh_s32)(sh_s16)x->r[SH_AX] * (sh_s16)v; x->r[SH_AX] = (sh_u16)r;
                  x->r[SH_DX] = (sh_u16)((sh_u32)r >> 16); setf(x, CF | OF, r != (sh_s16)r); break; }
        case 6: {
            sh_u32 a = ((sh_u32)x->r[SH_DX] << 16) | x->r[SH_AX];
            if (!v || a / v > 0xFFFFul) { do_int(x, 0); return; }
            x->r[SH_AX] = (sh_u16)(a / v); x->r[SH_DX] = (sh_u16)(a % v);
            break;
        }
        default: {
            sh_s32 a = (sh_s32)(((sh_u32)x->r[SH_DX] << 16) | x->r[SH_AX]), q;
            if (!v) { do_int(x, 0); return; }
            q = a / (sh_s16)v;
            if (q > 32767L || q < -32768L) { do_int(x, 0); return; }
            x->r[SH_AX] = (sh_u16)q; x->r[SH_DX] = (sh_u16)(a % (sh_s16)v);
        }
        }
    }
}

/* ---- the instruction ---- */

static void step(sh_x86 *x)
{
    op o;
    sh_u8 b;
    sh_u16 start_ip = x->ip;
    o.x = x; o.seg = -1; o.rep = 0; o.ea = 0; o.mod = 3; o.reg = o.rm = 0;
    for (;;) {                                       /* prefixes */
        b = fetch8(x);
        if (b == 0x26) o.seg = SH_ES;
        else if (b == 0x2E) o.seg = SH_CS;
        else if (b == 0x36) o.seg = SH_SS;
        else if (b == 0x3E) o.seg = SH_DS;
        else if (b == 0xF2 || b == 0xF3) o.rep = b;
        else if (b == 0xF0) ;
        else break;
    }
    if (b < 0x40 && (b & 7) < 6) {                   /* the ALU block */
        int k = b >> 3, w = b & 1;
        sh_u32 r;
        switch (b & 7) {
        case 0: modrm(&o); r = alu(x, k, rm8(&o), get_r8(x, o.reg), 0); if (k != 7) set_rm8(&o, (sh_u8)r); break;
        case 1: modrm(&o); r = alu(x, k, rm16(&o), x->r[o.reg], 1); if (k != 7) set_rm16(&o, (sh_u16)r); break;
        case 2: modrm(&o); r = alu(x, k, get_r8(x, o.reg), rm8(&o), 0); if (k != 7) set_r8(x, o.reg, (sh_u8)r); break;
        case 3: modrm(&o); r = alu(x, k, x->r[o.reg], rm16(&o), 1); if (k != 7) x->r[o.reg] = (sh_u16)r; break;
        case 4: r = alu(x, k, (sh_u8)x->r[SH_AX], fetch8(x), 0); if (k != 7) set_r8(x, 0, (sh_u8)r); break;
        default: r = alu(x, k, x->r[SH_AX], fetch16(x), 1); if (k != 7) x->r[SH_AX] = (sh_u16)r; break;
        }
        (void)w;
        return;
    }
    switch (b) {
    case 0x06: case 0x0E: case 0x16: case 0x1E: sh_x86_push(x, x->s[b >> 3]); return;
    case 0x07: case 0x17: case 0x1F: x->s[b >> 3] = pop(x); return;
    case 0x27: case 0x2F: {                          /* DAA, DAS */
        sh_u8 al = (sh_u8)x->r[SH_AX], old = al;
        int cf = (x->flags & CF) != 0;
        if ((al & 0x0F) > 9 || (x->flags & AF)) {
            al = (sh_u8)(b == 0x27 ? al + 6 : al - 6);
            x->flags |= AF;
        } else x->flags &= (sh_u16)~AF;
        if (old > 0x99 || cf) { al = (sh_u8)(b == 0x27 ? al + 0x60 : al - 0x60); x->flags |= CF; }
        else x->flags &= (sh_u16)~CF;
        set_r8(x, 0, al);
        szp(x, al, 0);
        return;
    }
    case 0x37: case 0x3F: {                          /* AAA, AAS */
        sh_u16 ax = x->r[SH_AX];
        if ((ax & 0x0F) > 9 || (x->flags & AF)) {
            ax = (sh_u16)(b == 0x37 ? ax + 0x106 : ax - 0x106);
            x->flags |= AF | CF;
        } else x->flags &= (sh_u16)~(AF | CF);
        x->r[SH_AX] = (sh_u16)(ax & 0xFF0F);
        return;
    }
    }
    if (b >= 0x40 && b < 0x50) { x->r[b & 7] = (sh_u16)incdec(x, x->r[b & 7], b >= 0x48, 1); return; }
    if (b >= 0x50 && b < 0x58) {                     /* PUSH SP: the 8086 pushes SP as decremented */
        sh_u16 v = x->r[b & 7];
        if ((b & 7) == SH_SP) v = (sh_u16)(v - 2);
        sh_x86_push(x, v);
        return;
    }
    if (b >= 0x58 && b < 0x60) { sh_u16 v = pop(x); x->r[b & 7] = v; return; }
    if (b >= 0x70 && b < 0x80) {
        sh_s8 d = (sh_s8)fetch8(x);
        if (cond(x, b & 15)) x->ip = (sh_u16)(x->ip + d);
        return;
    }
    if (b >= 0x91 && b <= 0x97) { sh_u16 t = x->r[SH_AX]; x->r[SH_AX] = x->r[b & 7]; x->r[b & 7] = t; return; }
    if (b >= 0xB0 && b < 0xB8) { set_r8(x, b & 7, fetch8(x)); return; }
    if (b >= 0xB8 && b < 0xC0) { x->r[b & 7] = fetch16(x); return; }
    if (b >= 0xD8 && b <= 0xDF) { modrm(&o); return; } /* no FPU: the escape is skipped */

    switch (b) {
    case 0x60: {                                     /* PUSHA */
        sh_u16 sp = x->r[SH_SP];
        int i;
        for (i = 0; i < 8; i++) sh_x86_push(x, i == SH_SP ? sp : x->r[i]);
        return;
    }
    case 0x61: {                                     /* POPA */
        int i;
        for (i = 7; i >= 0; i--) { sh_u16 v = pop(x); if (i != SH_SP) x->r[i] = v; }
        return;
    }
    case 0x62: modrm(&o); return;                    /* BOUND: never out of bounds here */
    case 0x68: sh_x86_push(x, fetch16(x)); return;
    case 0x6A: sh_x86_push(x, (sh_u16)(sh_s16)(sh_s8)fetch8(x)); return;
    case 0x69: case 0x6B: {
        sh_s32 a, v, r;
        modrm(&o);
        a = (sh_s16)rm16(&o);
        v = b == 0x69 ? (sh_s16)fetch16(x) : (sh_s8)fetch8(x);
        r = a * v;
        x->r[o.reg] = (sh_u16)r;
        setf(x, CF | OF, r != (sh_s16)r);
        return;
    }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F:
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB:
    case 0xAC: case 0xAD: case 0xAE: case 0xAF:
        string_op(&o, b);
        return;
    case 0x80: case 0x81: case 0x82: case 0x83: {
        sh_u32 r, v;
        int w = b & 1;
        modrm(&o);
        if (w) {
            sh_u16 a = rm16(&o);
            v = b == 0x83 ? (sh_u16)(sh_s16)(sh_s8)fetch8(x) : fetch16(x);
            r = alu(x, o.reg, a, v, 1);
            if (o.reg != 7) set_rm16(&o, (sh_u16)r);
        } else {
            sh_u8 a = rm8(&o);
            v = fetch8(x);
            r = alu(x, o.reg, a, v, 0);
            if (o.reg != 7) set_rm8(&o, (sh_u8)r);
        }
        return;
    }
    case 0x84: modrm(&o); alu(x, 4, rm8(&o), get_r8(x, o.reg), 0); return;
    case 0x85: modrm(&o); alu(x, 4, rm16(&o), x->r[o.reg], 1); return;
    case 0x86: { sh_u8 t; modrm(&o); t = rm8(&o); set_rm8(&o, get_r8(x, o.reg)); set_r8(x, o.reg, t); return; }
    case 0x87: { sh_u16 t; modrm(&o); t = rm16(&o); set_rm16(&o, x->r[o.reg]); x->r[o.reg] = t; return; }
    case 0x88: modrm(&o); set_rm8(&o, get_r8(x, o.reg)); return;
    case 0x89: modrm(&o); set_rm16(&o, x->r[o.reg]); return;
    case 0x8A: modrm(&o); set_r8(x, o.reg, rm8(&o)); return;
    case 0x8B: modrm(&o); x->r[o.reg] = rm16(&o); return;
    case 0x8C: modrm(&o); set_rm16(&o, x->s[o.reg & 3]); return;
    case 0x8D: {                                     /* LEA: the offset alone */
        sh_u16 save[4];
        int i;
        for (i = 0; i < 4; i++) { save[i] = x->s[i]; x->s[i] = 0; }
        modrm(&o);
        for (i = 0; i < 4; i++) x->s[i] = save[i];
        x->r[o.reg] = (sh_u16)o.ea;
        return;
    }
    case 0x8E: modrm(&o); x->s[o.reg & 3] = rm16(&o); return;
    case 0x8F: { sh_u16 v = pop(x); modrm(&o); set_rm16(&o, v); return; }
    case 0x90: return;
    case 0x98: x->r[SH_AX] = (sh_u16)(sh_s16)(sh_s8)(sh_u8)x->r[SH_AX]; return;
    case 0x99: x->r[SH_DX] = (x->r[SH_AX] & 0x8000) ? 0xFFFF : 0; return;
    case 0x9A: {
        sh_u16 ip = fetch16(x), cs = fetch16(x);
        sh_x86_push(x, x->s[SH_CS]); sh_x86_push(x, x->ip);
        x->ip = ip; x->s[SH_CS] = cs;
        return;
    }
    case 0x9B: return;
    case 0x9C: sh_x86_push(x, (sh_u16)(x->flags | 0xF002)); return;
    case 0x9D: x->flags = (sh_u16)(pop(x) & 0x0FD5); return;
    case 0x9E: x->flags = (sh_u16)((x->flags & 0xFF00) | ((x->r[SH_AX] >> 8) & 0xD5)); return;
    case 0x9F: set_r8(x, 4, (sh_u8)(x->flags | 2)); return;
    case 0xA0: set_r8(x, 0, sh_x86_rb(x, SH_LIN(x->s[o.seg >= 0 ? o.seg : SH_DS], fetch16(x)))); return;
    case 0xA1: x->r[SH_AX] = sh_x86_rw(x, SH_LIN(x->s[o.seg >= 0 ? o.seg : SH_DS], fetch16(x))); return;
    case 0xA2: sh_x86_wb(x, SH_LIN(x->s[o.seg >= 0 ? o.seg : SH_DS], fetch16(x)), (sh_u8)x->r[SH_AX]); return;
    case 0xA3: sh_x86_ww(x, SH_LIN(x->s[o.seg >= 0 ? o.seg : SH_DS], fetch16(x)), x->r[SH_AX]); return;
    case 0xA8: alu(x, 4, (sh_u8)x->r[SH_AX], fetch8(x), 0); return;
    case 0xA9: alu(x, 4, x->r[SH_AX], fetch16(x), 1); return;
    case 0xC0: case 0xC1: case 0xD0: case 0xD1: case 0xD2: case 0xD3: {
        int w = b & 1, n;
        modrm(&o);
        n = b < 0xD0 ? fetch8(x) : b < 0xD2 ? 1 : (sh_u8)x->r[SH_CX];
        if (w) set_rm16(&o, (sh_u16)shift(x, o.reg, rm16(&o), n, 1));
        else set_rm8(&o, (sh_u8)shift(x, o.reg, rm8(&o), n, 0));
        return;
    }
    case 0xC2: { sh_u16 n = fetch16(x); x->ip = pop(x); x->r[SH_SP] = (sh_u16)(x->r[SH_SP] + n); return; }
    case 0xC3: x->ip = pop(x); return;
    case 0xC4: case 0xC5:
        modrm(&o);
        x->r[o.reg] = sh_x86_rw(x, o.ea);
        x->s[b == 0xC4 ? SH_ES : SH_DS] = sh_x86_rw(x, o.ea + 2);
        return;
    case 0xC6: modrm(&o); set_rm8(&o, fetch8(x)); return;
    case 0xC7: modrm(&o); set_rm16(&o, fetch16(x)); return;
    case 0xC8: {                                     /* ENTER */
        sh_u16 size = fetch16(x), fp;
        sh_u8 level = (sh_u8)(fetch8(x) & 31);
        sh_x86_push(x, x->r[SH_BP]);
        fp = x->r[SH_SP];
        if (level) {
            int i;
            for (i = 1; i < level; i++) {
                x->r[SH_BP] = (sh_u16)(x->r[SH_BP] - 2);
                sh_x86_push(x, sh_x86_rw(x, SH_LIN(x->s[SH_SS], x->r[SH_BP])));
            }
            sh_x86_push(x, fp);
        }
        x->r[SH_BP] = fp;
        x->r[SH_SP] = (sh_u16)(x->r[SH_SP] - size);
        return;
    }
    case 0xC9: x->r[SH_SP] = x->r[SH_BP]; x->r[SH_BP] = pop(x); return;
    case 0xCA: { sh_u16 n = fetch16(x); x->ip = pop(x); x->s[SH_CS] = pop(x); x->r[SH_SP] = (sh_u16)(x->r[SH_SP] + n); return; }
    case 0xCB: x->ip = pop(x); x->s[SH_CS] = pop(x); return;
    case 0xCC: do_int(x, 3); return;
    case 0xCD: do_int(x, fetch8(x)); return;
    case 0xCE: if (x->flags & OF) do_int(x, 4); return;
    case 0xCF: x->ip = pop(x); x->s[SH_CS] = pop(x); x->flags = (sh_u16)(pop(x) & 0x0FD5); return;
    case 0xD4: {                                     /* AAM */
        sh_u8 n = fetch8(x), al = (sh_u8)x->r[SH_AX];
        if (!n) { do_int(x, 0); return; }
        x->r[SH_AX] = (sh_u16)(((al / n) << 8) | (al % n));
        szp(x, (sh_u8)x->r[SH_AX], 0);
        return;
    }
    case 0xD5: {                                     /* AAD */
        sh_u8 n = fetch8(x);
        sh_u8 al = (sh_u8)((sh_u8)x->r[SH_AX] + (sh_u8)(x->r[SH_AX] >> 8) * n);
        x->r[SH_AX] = al;
        szp(x, al, 0);
        return;
    }
    case 0xD6: set_r8(x, 0, (sh_u8)((x->flags & CF) ? 0xFF : 0)); return;
    case 0xD7:
        set_r8(x, 0, sh_x86_rb(x, SH_LIN(x->s[o.seg >= 0 ? o.seg : SH_DS],
                                         (sh_u16)(x->r[SH_BX] + (sh_u8)x->r[SH_AX]))));
        return;
    case 0xE0: case 0xE1: case 0xE2: {
        sh_s8 d = (sh_s8)fetch8(x);
        int z = (x->flags & ZF) != 0;
        x->r[SH_CX]--;
        if (x->r[SH_CX] && (b == 0xE2 || (b == 0xE1 ? z : !z))) x->ip = (sh_u16)(x->ip + d);
        return;
    }
    case 0xE3: { sh_s8 d = (sh_s8)fetch8(x); if (!x->r[SH_CX]) x->ip = (sh_u16)(x->ip + d); return; }
    case 0xE4: { sh_u8 p = fetch8(x); set_r8(x, 0, x->in ? x->in(x->ctx, p) : 0xFF); return; }
    case 0xE5: {
        sh_u8 p = fetch8(x);
        x->r[SH_AX] = x->in ? (sh_u16)(x->in(x->ctx, p) | ((sh_u16)x->in(x->ctx, (sh_u16)(p + 1)) << 8)) : 0xFFFF;
        return;
    }
    case 0xE6: { sh_u8 p = fetch8(x); if (x->out) x->out(x->ctx, p, (sh_u8)x->r[SH_AX]); return; }
    case 0xE7: {
        sh_u8 p = fetch8(x);
        if (x->out) { x->out(x->ctx, p, (sh_u8)x->r[SH_AX]); x->out(x->ctx, (sh_u16)(p + 1), (sh_u8)(x->r[SH_AX] >> 8)); }
        return;
    }
    case 0xE8: { sh_u16 d = fetch16(x); sh_x86_push(x, x->ip); x->ip = (sh_u16)(x->ip + d); return; }
    case 0xE9: { sh_u16 d = fetch16(x); x->ip = (sh_u16)(x->ip + d); return; }
    case 0xEA: { sh_u16 ip = fetch16(x), cs = fetch16(x); x->ip = ip; x->s[SH_CS] = cs; return; }
    case 0xEB: { sh_s8 d = (sh_s8)fetch8(x); x->ip = (sh_u16)(x->ip + d); return; }
    case 0xEC: set_r8(x, 0, x->in ? x->in(x->ctx, x->r[SH_DX]) : 0xFF); return;
    case 0xED:
        x->r[SH_AX] = x->in ? (sh_u16)(x->in(x->ctx, x->r[SH_DX]) | ((sh_u16)x->in(x->ctx, (sh_u16)(x->r[SH_DX] + 1)) << 8)) : 0xFFFF;
        return;
    case 0xEE: if (x->out) x->out(x->ctx, x->r[SH_DX], (sh_u8)x->r[SH_AX]); return;
    case 0xEF:
        if (x->out) { x->out(x->ctx, x->r[SH_DX], (sh_u8)x->r[SH_AX]); x->out(x->ctx, (sh_u16)(x->r[SH_DX] + 1), (sh_u8)(x->r[SH_AX] >> 8)); }
        return;
    case 0xF4: x->stop = 1; return;
    case 0xF5: x->flags ^= CF; return;
    case 0xF6: case 0xF7: {
        int w = b & 1;
        modrm(&o);
        switch (o.reg) {
        case 0: case 1:
            if (w) alu(x, 4, rm16(&o), fetch16(x), 1); else alu(x, 4, rm8(&o), fetch8(x), 0);
            break;
        case 2: if (w) set_rm16(&o, (sh_u16)~rm16(&o)); else set_rm8(&o, (sh_u8)~rm8(&o)); break;
        case 3:
            if (w) set_rm16(&o, (sh_u16)alu(x, 5, 0, rm16(&o), 1));
            else set_rm8(&o, (sh_u8)alu(x, 5, 0, rm8(&o), 0));
            break;
        default: muldiv(&o, o.reg, w); break;
        }
        return;
    }
    case 0xF8: x->flags &= (sh_u16)~CF; return;
    case 0xF9: x->flags |= CF; return;
    case 0xFA: x->flags &= (sh_u16)~IF; return;
    case 0xFB: x->flags |= IF; return;
    case 0xFC: x->flags &= (sh_u16)~DF; return;
    case 0xFD: x->flags |= DF; return;
    case 0xFE:
        modrm(&o);
        if (o.reg < 2) { set_rm8(&o, (sh_u8)incdec(x, rm8(&o), o.reg, 0)); return; }
        break;
    case 0xFF:
        modrm(&o);
        switch (o.reg) {
        case 0: case 1: set_rm16(&o, (sh_u16)incdec(x, rm16(&o), o.reg, 1)); return;
        case 2: { sh_u16 t = rm16(&o); sh_x86_push(x, x->ip); x->ip = t; return; }
        case 3: {
            sh_u16 ip = sh_x86_rw(x, o.ea), cs = sh_x86_rw(x, o.ea + 2);
            sh_x86_push(x, x->s[SH_CS]); sh_x86_push(x, x->ip);
            x->ip = ip; x->s[SH_CS] = cs;
            return;
        }
        case 4: x->ip = rm16(&o); return;
        case 5: x->ip = sh_x86_rw(x, o.ea); x->s[SH_CS] = sh_x86_rw(x, o.ea + 2); return;
        case 6: sh_x86_push(x, rm16(&o)); return;
        }
        break;
    }
    x->ip = start_ip;                                /* not known: stop where it is */
    x->bad = 1;
    x->stop = 1;
}

long sh_x86_run(sh_x86 *x, long max)
{
    long n = 0;
    x->stop = 0;
    while (!x->stop && n < max) { step(x); n++; x->count++; }
    return n;
}
