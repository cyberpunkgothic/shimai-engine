/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the script machine.  See sh_vm.h. */
#include "sh_vm.h"
#include "sh_fix.h"

static sh_u16 w16(const sh_u8 *d, sh_u32 p) { return (sh_u16)(d[p] | (d[p + 1] << 8)); }

static void zero(void *p, sh_u32 n)
{
    sh_u8 *b = (sh_u8 *)p;
    while (n--) *b++ = 0;
}

static void copy(void *dst, const void *src, sh_u32 n)
{
    sh_u8 *d = (sh_u8 *)dst;
    const sh_u8 *s = (const sh_u8 *)src;
    while (n--) *d++ = *s++;
}

/* "cs102", "MT_1119.OVL" -> "CS102.OVL", "MT_1119.OVL", cut to 8.3 as DOS does.
 * A name ends at the first character no file name has: 3SIS's SK_306 asks for
 * 'SK_303.OVL",0' (a slip in JAST's script source, quirks.md Q8), which is SK_303.OVL. */
static void set_name(char *dst, const char *src, int n)
{
    int i = 0, k = 0, dot = -1;
    while (src[i] && (n < 0 || i < n)) {
        char c = src[i++];
        if (c == '"' || c == ',' || c == ' ' || (unsigned char)c < 0x20) break;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c == '.') { if (dot >= 0) break; dot = k; dst[k++] = c; continue; }
        if (dot < 0 ? k >= 8 : k - dot > 3) continue;
        dst[k++] = c;
    }
    if (dot < 0) { dst[k++] = '.'; dst[k++] = 'O'; dst[k++] = 'V'; dst[k++] = 'L'; }
    dst[k] = 0;
}

void sh_vm_init(sh_vm *vm, const char *first_script, sh_u32 seed)
{
    zero(vm, sizeof *vm);
    vm->rnd = seed ? seed : 1;
    set_name(vm->want, first_script, -1);
    vm->names[0][0] = 0;
    vm->cur[0] = 0;
    vm->pc = 0xFFFFFFFFul;           /* no script yet: run() asks for vm->want */
}

/* ---- the text box ---------------------------------------------------------------- */

/* T_ADV1 0xC93B and friends (doc/text.md).  Every change to the screen is a SH_EV_TEXT. */

static int t_ev(sh_vm *vm, int op)
{
    vm->t_op = (sh_u8)op;
    return SH_EV_TEXT;
}

/* Clear the box (it opens if it was closed) and print from the top again. */
static int box_clear(sh_vm *vm)
{
    int i, op = vm->box_open ? SH_T_CLEAR : SH_T_OPEN;
    for (i = 0; i < SH_TEXT_LINES; i++) vm->text[i][0] = 0;
    vm->row = vm->col = 0;
    vm->box_open = 1;
    return t_ev(vm, op);
}

static void newline(sh_vm *vm)
{
    vm->col = 0;
    if (vm->row < 255) vm->row++;
}

/* Print the chunk: as much as fits on the line, then wrap; past the third line, wait for a
 * key and clear.  Returns an event, or 0 when the chunk is out. */
static int text_flow(sh_vm *vm)
{
    int n, k;
    if (vm->tstate == 1) { vm->tstate = 2; return SH_EV_WAITKEY; }
    if (vm->tstate == 2) { vm->tstate = 0; return box_clear(vm); }
    if (vm->chunk_pos >= vm->chunk_len) { vm->chunk_pos = vm->chunk_len = 0; return 0; }
    if (!vm->box_open) { vm->box_open = 1; return t_ev(vm, SH_T_OPEN); }
    n = vm->chunk_len - vm->chunk_pos;
    if (vm->col + n > SH_BOX_COLS) n = SH_BOX_COLS - vm->col;
    vm->t_col = vm->col;
    vm->t_row = vm->row;
    vm->t_len = (sh_u8)n;
    vm->t_str = vm->chunk + vm->chunk_pos;
    if (vm->row < SH_TEXT_LINES) {            /* (a call prints over what is there) */
        char *l = vm->text[vm->row];
        int end = 0;
        while (end < SH_BOX_COLS && l[end]) end++;
        for (k = end; k < vm->col; k++) l[k] = ' ';
        for (k = 0; k < n; k++) l[vm->col + k] = vm->t_str[k];
        if (vm->col + n > end) l[vm->col + n] = 0;
    }
    vm->chunk_pos = (sh_u16)(vm->chunk_pos + n);
    vm->col = (sh_u8)(vm->col + n);
    if (vm->col >= SH_BOX_COLS) newline(vm);
    if (vm->row >= SH_BOX_FULL) vm->tstate = 1;
    return t_ev(vm, SH_T_PRINT);
}

/* Text at pc: everything up to the next command byte, with %nnn names put in. */
static sh_u32 put_text(sh_vm *vm, const sh_u8 *d, sh_u32 len)
{
    sh_u32 p = 0;
    int n = 0;
    while (p < len && d[p] >= 0x20 && n < SH_CHUNK - 16) {
        if (d[p] == '%' && p + 3 < len && d[p + 1] >= '0' && d[p + 1] <= '9') {
            int k = (d[p + 1] - '0') * 100 + (d[p + 2] - '0') * 10 + (d[p + 3] - '0');
            const char *s = (k >= 1 && k <= SH_NAMES) ? vm->names[k - 1] : "";
            while (*s && n < SH_CHUNK - 1) vm->chunk[n++] = *s++;
            p += 4;
        } else {
            vm->chunk[n++] = (char)d[p++];
        }
    }
    vm->chunk_len = (sh_u16)n;
    vm->chunk_pos = 0;
    return p;
}

static void take_chunk(sh_vm *vm)
{
    const sh_u8 *d = vm->sc.d;
    sh_u32 p = vm->pc, e = p;
    if (vm->fix_text) {          /* a typing slip put right (quirks.md Q27): the text as a whole */
        sh_u8 fixed[SH_FIX_MAX];
        int n;
        while (e < vm->sc.len && d[e] >= 0x20 && e - p < SH_FIX_MAX / 2) e++;
        n = e - p < SH_FIX_MAX / 2 ? sh_text_fix(vm->cur, d + p, e - p, fixed) : -1;
        if (n >= 0) { put_text(vm, fixed, (sh_u32)n); vm->pc = e; return; }
    }
    vm->pc = p + put_text(vm, d + p, vm->sc.len - p);
}

/* The program's text loop ends at 00: wait for a key, then close the box.  (Commands that
 * leave it otherwise - 02-05, 0F, 10 - go straight out: no wait, the box stays open.)
 * 0 when done; call again with pc unchanged until then. */
static int loop_exit(sh_vm *vm, int wait)
{
    if (vm->step == 0) { vm->step = 1; if (wait) return SH_EV_WAITKEY; }
    if (vm->step == 1) {
        vm->step = 2;
        if (vm->box_open) { vm->box_open = 0; return t_ev(vm, SH_T_CLOSE); }
    }
    vm->step = 0;
    return 0;
}

/* ---- scripts ---------------------------------------------------------------------- */

static void push_frame(sh_vm *vm, sh_u32 pc)
{
    sh_frame *f;
    if (vm->depth == SH_STACK) {              /* drop the oldest: long chains never return */
        int i;
        for (i = 0; i + 1 < SH_STACK; i++) copy(&vm->stack[i], &vm->stack[i + 1], sizeof(sh_frame));
        vm->depth--;
    }
    f = &vm->stack[vm->depth++];
    copy(f->name, vm->cur, SH_NAME_LEN);
    f->pc = (sh_u16)pc;
    copy(f->local, vm->local, sizeof vm->local);
    copy(f->verb_off, vm->verb_off, sizeof vm->verb_off);
    copy(f->subj_off, vm->subj_off, sizeof vm->subj_off);
    copy(f->ret, vm->ret, sizeof vm->ret);
    copy(f->ret_row, vm->ret_row, sizeof vm->ret_row);
    copy(f->ret_col, vm->ret_col, sizeof vm->ret_col);
    f->nret = vm->nret;
}

/* A block of code starts (a script, a choice): the program clears the box and prints from
 * the top (T_ADV1 0xD07C, 0xD75B). */
static void block_start(sh_vm *vm)
{
    vm->need_clear = 1;
    vm->step = vm->tstate = 0;
    vm->chunk_len = vm->chunk_pos = 0;
}

int sh_vm_enter(sh_vm *vm, const sh_u8 *data, sh_u32 len, int ver_hint)
{
    if (sh_script_load(&vm->sc, data, len, ver_hint) != SH_OK) {
        vm->err = "bad script header";
        return SH_ERR_DATA;
    }
    copy(vm->cur, vm->want, SH_NAME_LEN);
    vm->in_choice = 0;
    if (vm->resume && vm->depth) {
        sh_frame *f = &vm->stack[--vm->depth];
        vm->pc = f->pc;
        copy(vm->local, f->local, sizeof vm->local);
        copy(vm->verb_off, f->verb_off, sizeof vm->verb_off);
        copy(vm->subj_off, f->subj_off, sizeof vm->subj_off);
        copy(vm->ret, f->ret, sizeof vm->ret);
        copy(vm->ret_row, f->ret_row, sizeof vm->ret_row);
        copy(vm->ret_col, f->ret_col, sizeof vm->ret_col);
        vm->nret = f->nret;
    } else {
        zero(vm->local, sizeof vm->local);
        zero(vm->verb_off, sizeof vm->verb_off);
        zero(vm->subj_off, sizeof vm->subj_off);
        vm->nret = 0;
        vm->pc = vm->sc.bc;
        vm->first_pic = vm->sc.ver == 2 && vm->sc.ngfx;      /* draw the first picture first */
    }
    vm->resume = 0;
    block_start(vm);
    return SH_OK;
}

int sh_vm_verb_on(const sh_vm *vm, int v)
{
    return v >= 0 && v < vm->sc.nverbs && !vm->verb_off[v];
}

int sh_vm_subj_on(const sh_vm *vm, int v, int s)
{
    return sh_vm_verb_on(vm, v) && s >= 0 && s < vm->sc.nsubj[v] && !vm->subj_off[v][s];
}

int sh_vm_choose(sh_vm *vm, int v, int s)
{
    int i;
    sh_u8 sj = (sh_u8)(s < 0 ? 0xFF : s);
    for (i = 0; i < vm->sc.nchoices; i++) {
        const sh_choice *c = &vm->sc.choice[i];
        if (c->verb == v && c->subj == sj) {
            sh_s16 n = vm->local[c->var];
            if (n < 0) n = 0;
            if (n >= c->ntargets) n = (sh_s16)(c->ntargets - 1);
            vm->pc = c->target[n];
            vm->in_choice = 1;
            vm->nret = 0;
            block_start(vm);
            return SH_OK;
        }
    }
    return SH_ERR_DATA;
}

void sh_vm_key(sh_vm *vm)
{
    (void)vm;                                 /* what follows a key is the next event's */
}

static sh_u32 rnd(sh_vm *vm)
{
    vm->rnd = vm->rnd * 1103515245ul + 12345ul;
    return (vm->rnd >> 16) & 0x7FFF;
}

/* 00: the program's text loop ends: wait for a key (even with nothing printed: T_ADV1
 * 0xCFFD), close the box; then the menu, or back to the script we came from.  pc stays on
 * the 00 until the wait and the close are done. */
static int end_flow(sh_vm *vm);

static int op_end(sh_vm *vm)
{
    int v = loop_exit(vm, 1);
    if (v) return v;
    return end_flow(vm);
}

/* where the code goes after its end (03 goes there too, without the wait) */
static int end_flow(sh_vm *vm)
{
    int v;
    if (vm->nret) {                           /* the end of called code returns from the call */
        vm->nret--;
        vm->pc = vm->ret[vm->nret];
        vm->row = vm->ret_row[vm->nret];
        vm->col = vm->ret_col[vm->nret];
        return 0;
    }
    for (v = 0; v < vm->sc.nverbs; v++)
        if (sh_vm_verb_on(vm, v)) break;
    if (v < vm->sc.nverbs) {
        vm->in_choice = 0;
        return SH_EV_CHOICE;
    }
    if (vm->depth) {
        copy(vm->want, vm->stack[vm->depth - 1].name, SH_NAME_LEN);
        vm->resume = 1;
        return SH_EV_SCRIPT;
    }
    return SH_EV_DONE;
}

/* A call runs the program's text loop again, printing from the top of the box without
 * clearing it (T_ADV1 0xB5CF, 0xB63E); the caller's place comes back with the return. */
static void push_call(sh_vm *vm, sh_u32 ret)
{
    if (vm->nret < SH_CALLS) {
        vm->ret[vm->nret] = (sh_u16)ret;
        vm->ret_row[vm->nret] = vm->row;
        vm->ret_col[vm->nret] = vm->col;
        vm->nret++;
    }
    vm->row = vm->col = 0;
}

static int op_0b(sh_vm *vm)
{
    const sh_u8 *d = vm->sc.d;
    sh_u32 p = vm->pc;
    sh_s16 *L = vm->local;
    sh_u8 a = d[p + 2], b = d[p + 3], c = d[p + 4];
    int i, n;
    switch (d[p + 1]) {
    case 0x01: L[a] = (sh_s16)(L[a] + (sh_s8)b); vm->pc += 4; return 0;
    case 0x02: L[a] = (sh_s16)(L[a] + L[b]); vm->pc += 4; return 0;
    case 0x03: L[a] = (sh_s16)(L[a] - L[b]); vm->pc += 4; return 0;
    case 0x04: L[a] = L[b]; vm->pc += 4; return 0;
    case 0x05: L[a] = b; vm->pc += 4; return 0;
    case 0x06: L[a] = (sh_s16)(L[b] - L[c]); vm->pc += 5; return 0;
    case 0x07: L[a] = (sh_s16)(L[b] - c); vm->pc += 5; return 0;
    case 0x08: L[a] = (sh_s16)(L[b] & L[c]); vm->pc += 5; return 0;
    case 0x09: L[a] = (sh_s16)(L[b] | L[c]); vm->pc += 5; return 0;
    case 0x0A:
        vm->pc += 3;
        if (L[a] == 0) { vm->pc -= 3; return -1; }   /* act as 00 here */
        return 0;
    case 0x0B: case 0x0C: {                   /* 0B-0B n dest src...: n counts dest too */
        sh_s16 r = L[b];
        for (i = 1; i < a; i++)
            r = (sh_s16)(d[p + 1] == 0x0B ? (r & L[d[p + 3 + i]]) : (r | L[d[p + 3 + i]]));
        L[b] = r;
        vm->pc += 3u + a;
        return 0;
    }
    case 0x0F: case 0x10: vm->pc += 4u + b; return 0;   /* not used by these games */
    case 0x14: L[a] = (sh_s16)(b ? rnd(vm) % b : 0); vm->pc += 4; return 0;
    case 0x15: vm->arg = (sh_s16)(L[a] + 1); vm->pc += 3; return SH_EV_SONG;
    case 0x32: case 0x33: case 0x34: case 0x35: {
        sh_s16 v = L[a];
        int t = d[p + 1] == 0x32 ? v > 0 : d[p + 1] == 0x33 ? v == 0 : d[p + 1] == 0x34 ? v < 0 : v != 0;
        vm->pc = t ? w16(d, p + 3) : p + 5;
        return 0;
    }
    case 0x36: vm->pc = w16(d, p + 2); return 0;
    case 0x37:                                /* case jump: inline table */
        vm->pc = w16(d, p + 3 + 2u * (sh_u16)(L[a] < 0 ? 0 : L[a]));
        return 0;
    case 0x38:
        push_call(vm, p + 4);
        vm->pc = w16(d, p + 2);
        return 0;
    case 0x39: {                              /* case call: inline table to FFFF */
        sh_u32 q = p + 3, t;
        n = L[a] < 0 ? 0 : L[a];
        while (q + 1 < vm->sc.len && w16(d, q) != 0xFFFF) q += 2;
        if (p + 3 + 2u * n >= q) { vm->pc = q + 2; return 0; }
        t = w16(d, p + 3 + 2u * n);
        push_call(vm, q + 2);
        vm->pc = t;
        return 0;
    }
    }
    vm->err = "unknown 0B command";
    return SH_EV_ERROR;
}

/* v3 13-...: picture commands */
static int op_13(sh_vm *vm)
{
    const sh_u8 *d = vm->sc.d;
    sh_u32 q = vm->pc + 1;
    sh_gfxcmd *g = &vm->gfx;
    int n = 0;
    zero(g, sizeof *g);
    g->raw = d + q;
    if (d[q] == 0x10 || d[q] == 0x0F) {
        g->kind = d[q] == 0x10 ? SH_G_STASH_SAVE : SH_G_STASH_LOAD;
        g->rawlen = 1;
        vm->pc = q + 1;
        return SH_EV_GFX;
    }
    g->kind = SH_G_SET;
    while (q < vm->sc.len) {
        sh_u8 c = d[q];
        if (c == 0) { q++; break; }
        if (c >= 0x21 && c <= 0x7E) {
            while (q < vm->sc.len && d[q] >= 0x21 && d[q] <= 0x7E) {
                if (n < SH_NAME_LEN - 1) g->name[n++] = (char)d[q];
                q++;
            }
            g->name[n] = 0;
            g->parts |= SH_GS_NAME;
            continue;
        }
        switch (c) {
        case 0x01: g->parts |= SH_GS_OVERLAY; break;
        case 0x02: g->parts |= SH_GS_TRANSITION; break;
        case 0x03: g->parts |= SH_GS_SPRITE; break;
        case 0x04: g->parts |= SH_GS_BG; break;
        case 0x09: g->parts |= SH_GS_TRANSP; break;
        case 0x0A: g->parts |= SH_GS_OPAQUE; break;
        case 0x0D: g->parts |= SH_GS_X; g->x = (sh_u16)(d[q + 1] * 8); g->y = d[q + 2]; q += 2; break;
        case 0x0E: g->parts |= SH_GS_STYLE | SH_GS_TRANSITION; g->style = d[q + 1]; q++; break;
        case 0x11: g->parts |= SH_GS_ANIMFRAME; break;
        default: break;                       /* 05-08, 0B, 0C: palette and timing details */
        }
        q++;
    }
    g->rawlen = q - (sh_u32)(g->raw - d);
    vm->pc = q;
    return SH_EV_GFX;
}

static int op_15(sh_vm *vm)
{
    const sh_u8 *d = vm->sc.d;
    sh_u32 q = vm->pc + 2;
    sh_gfxcmd *g = &vm->gfx;
    sh_u8 sub = d[vm->pc + 1];
    int n = 0;
    zero(g, sizeof *g);
    if (sub == 1 || sub == 2) {
        g->kind = SH_G_ANIM_LOAD;
        g->slot = d[q++];
        g->screen = sub == 2;
        if (d[q] == 0x0D) { g->x = (sh_u16)(d[q + 1] * 8); g->y = d[q + 2]; g->parts = SH_GS_X; q += 3; }
        while (q < vm->sc.len && d[q]) {
            if (n < SH_NAME_LEN - 1) g->name[n++] = (char)d[q];
            q++;
        }
        g->name[n] = 0;
        vm->pc = q + 1;
        return SH_EV_GFX;
    }
    if (sub == 3) { g->kind = SH_G_ANIM_SHOW; g->slot = d[q]; vm->pc = q + 1; return SH_EV_GFX; }
    if (sub == 4 || sub == 5) { g->kind = SH_G_ANIM_STOP; g->parts = sub == 5; vm->pc = q; return SH_EV_GFX; }
    vm->pc = q;                               /* 15-06: unknown, no data */
    return 0;
}

static int v2_gfx(sh_vm *vm, int kind, int idx)
{
    sh_gfxcmd *g = &vm->gfx;
    const char *s;
    int n = 0;
    zero(g, sizeof *g);
    if (idx >= vm->sc.ngfx) return 0;         /* (3SIS SK_406 names one that isn't there) */
    g->kind = (sh_u8)kind;
    g->index = (sh_u8)idx;
    g->style = vm->sc.gfx[idx].transition;
    g->type = vm->sc.gfx[idx].type;
    s = (const char *)vm->sc.d + vm->sc.gfx[idx].name;
    while (s[n] && n < SH_NAME_LEN - 1) { g->name[n] = s[n]; n++; }
    g->name[n] = 0;
    return SH_EV_GFX;
}

int sh_vm_run(sh_vm *vm)
{
    for (;;) {
        const sh_u8 *d = vm->sc.d;
        sh_u32 p = vm->pc;
        sh_u8 o;
        int r;

        if (p == 0xFFFFFFFFul) return SH_EV_SCRIPT;          /* the first script */
        if (vm->first_pic) {                                  /* v2: a new script's first picture */
            vm->first_pic = 0;
            r = v2_gfx(vm, SH_G_FIRST, 0);
            if (r) return r;
        }
        if (vm->need_clear) { vm->need_clear = 0; return box_clear(vm); }
        if (vm->tstate || vm->chunk_len) {                    /* printing */
            r = text_flow(vm);
            if (r) return r;
            continue;
        }
        if (p >= vm->sc.len) { r = op_end(vm); if (r) return r; continue; }
        o = d[p];

        if (o >= 0x20) { take_chunk(vm); continue; }          /* text */
        switch (o) {
        case 0x00:
            r = op_end(vm); if (r) return r; continue;
        case 0x01:                                            /* wait, clear */
            if (vm->step == 0) { vm->step = 1; return SH_EV_WAITKEY; }
            vm->step = 0;
            vm->pc = p + 1;
            return box_clear(vm);
        case 0x0A:
            newline(vm);
            vm->pc = p + 1;
            continue;
        case 0x19:                                            /* nothing in either program */
            vm->pc = p + 1;
            continue;
        case 0x04: {
            int n = 0;
            while (p + 1 + n < vm->sc.len && d[p + 1 + n]) n++;
            push_frame(vm, p + 2 + n);
            set_name(vm->want, (const char *)d + p + 1, n);
            vm->resume = 0;
            vm->pc = p + 2 + n;
            return SH_EV_SCRIPT;
        }
        case 0x0B:
            r = op_0b(vm);
            if (r < 0) { r = op_end(vm); if (r) return r; continue; }
            if (r) return r;
            continue;
        case 0x0C: {
            sh_u8 a = d[p + 2], b = d[p + 3];
            if (d[p + 1] == 1) vm->local[a] = vm->global[b];
            else if (d[p + 1] == 2) vm->global[a] = vm->local[b];
            else if (d[p + 1] == 3) vm->global[a] = b;
            vm->pc = p + 4;
            continue;
        }
        case 0x10:
            vm->pc = p + 1;
            vm->arg = 0;
            return SH_EV_ENDING;
        case 0x12: {
            sh_u8 sub = d[p + 1], a = (sh_u8)(d[p + 2] - 1), b = (sh_u8)(d[p + 3] - 1);
            if (sub == 1 || sub == 2) {
                if (a < SH_MAX_VERBS) vm->verb_off[a] = sub == 1;
                vm->pc = p + 3;
            } else {                          /* 12-04/05 verb subject (both 1-based) */
                if (a < SH_MAX_VERBS && b < SH_MAX_SUBJ) vm->subj_off[a][b] = sub == 4;
                vm->pc = p + 4;
            }
            continue;
        }
        }

        if (vm->sc.ver == 2) {
            switch (o) {
            case 0x06: vm->pc = p + 2; r = v2_gfx(vm, SH_G_SHOW, d[p + 1]); if (r) return r; continue;
            case 0x07: vm->pc = p + 2; vm->arg = d[p + 1]; return SH_EV_SONG;
            case 0x09:                                        /* wait, new line */
                if (vm->step == 0) { vm->step = 1; return SH_EV_WAITKEY; }
                vm->step = 0;
                newline(vm);
                vm->pc = p + 1;
                continue;
            case 0x0F: vm->pc = p + 1; vm->arg = 255; return SH_EV_ENDING;
            case 0x11:
                if (d[p + 1] == 2) { vm->pc = p + 3; r = v2_gfx(vm, SH_G_ADD, d[p + 2]); if (r) return r; continue; }
                break;
            case 0x13: vm->pc = p + 2; vm->arg = d[p + 1]; vm->arg2 = SH_FX_FLASH; return SH_EV_EFFECT;
            case 0x14:                                        /* pause, then clear */
                if (vm->step == 0) { vm->step = 1; vm->arg = d[p + 1]; return SH_EV_PAUSE; }
                vm->step = 0;
                vm->pc = p + 2;
                return box_clear(vm);
            }
        } else {
            switch (o) {
            case 0x03:                                        /* return: no wait */
                r = end_flow(vm); if (r) return r; continue;
            case 0x06: vm->pc = p + 2; vm->arg = d[p + 1]; return SH_EV_SONG;
            case 0x08: vm->pc = p + 1; return SH_EV_WAITKEY;
            case 0x0F: vm->pc = p + 2; vm->arg = d[p + 1]; return SH_EV_ENDING;
            case 0x13: return op_13(vm);
            case 0x14:
                if (d[p + 1] == 1) {                         /* reset the listed globals */
                    int i, n = d[p + 2];
                    for (i = 0; i < n; i++) vm->global[d[p + 3 + i]] = 0;
                    vm->pc = p + 3u + n;
                    continue;
                }
                if (d[p + 1] == 3) {
                    zero(&vm->gfx, sizeof vm->gfx);
                    vm->gfx.kind = SH_G_BLACKOUT;
                    vm->gfx.style = d[p + 2];
                    vm->pc = p + 3;
                    return SH_EV_GFX;
                }
                vm->pc = p + 3;
                continue;
            case 0x15:
                r = op_15(vm);
                if (r) return r;
                continue;
            case 0x16: vm->pc = p + 2; vm->arg = d[p + 1]; vm->arg2 = SH_FX_FLASH; return SH_EV_EFFECT;
            case 0x17: vm->pc = p + 2; vm->arg = d[p + 1]; return SH_EV_PAUSE;
            case 0x18: vm->pc = p + 2; vm->arg = d[p + 1]; vm->arg2 = SH_FX_SHAKE; return SH_EV_EFFECT;
            }
        }
        vm->err = "unknown command";
        return SH_EV_ERROR;
    }
}
