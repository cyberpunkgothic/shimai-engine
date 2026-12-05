/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: an OVL script's header.  See sh_script.h. */
#include "sh_script.h"

static sh_u16 w16(const sh_u8 *d, sh_u32 p) { return (sh_u16)(d[p] | (d[p + 1] << 8)); }

const char *sh_script_str(const sh_script *s, sh_u16 ofs)
{
    return (const char *)s->d + ofs + 1;
}

static int find_verb(const sh_script *s, sh_u16 v)
{
    int i;
    for (i = 0; i < s->nverbs; i++)
        if (s->verb[i] == v) return i;
    /* the same string may be defined twice: compare text */
    for (i = 0; i < s->nverbs; i++) {
        const sh_u8 *a = s->d + s->verb[i] + 1, *b = s->d + v + 1;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b) return i;
    }
    return -1;
}

int sh_script_load(sh_script *s, const sh_u8 *d, sh_u32 len, int ver_hint)
{
    sh_u16 first, ptr[6], np, i, p, a, end;
    int k;

    s->d = d;
    s->len = len;
    s->nverbs = 0;
    s->nchoices = 0;
    s->ngfx = 0;
    if (len < 4) return SH_ERR_DATA;
    first = w16(d, 0);
    if (first != 0x0A && first != 0x0C) {        /* no header: bytecode from the start */
        s->ver = (sh_u8)ver_hint;
        s->bc = 0;
        return SH_OK;
    }
    s->ver = first == 0x0A ? 3 : 2;
    np = (sh_u16)(first / 2);
    if (np > 6) np = 6;
    for (i = 0; i < np; i++) ptr[i] = w16(d, i * 2u);
    if (ptr[1] + 2u > len) return SH_ERR_DATA;
    s->bc = w16(d, ptr[1]);
    if (s->bc > len || s->bc < first) return SH_ERR_DATA;

    /* option lists */
    for (i = ptr[2]; i + 1u < ptr[3] && s->nverbs < SH_MAX_VERBS; i += 2) {
        int v = s->nverbs;
        p = w16(d, i);
        if (p < first || p >= s->bc) break;
        a = w16(d, p);
        if (a == 0xFFFF || a < first || a >= s->bc) break;
        s->verb[v] = a;
        s->nsubj[v] = 0;
        for (p += 2; p + 1u < s->bc && s->nsubj[v] < SH_MAX_SUBJ; p += 2) {
            a = w16(d, p);
            if (a == 0xFFFF || a < first || a >= s->bc) break;
            s->subj[v][s->nsubj[v]++] = a;
        }
        s->nverbs++;
    }

    /* the picture list (v2) */
    if (s->ver == 2) {
        end = np > 4 ? ptr[4] : s->bc;
        for (i = ptr[3]; i + 1u < end && s->ngfx < SH_MAX_GFX; i += 2) {
            p = w16(d, i);
            if (p < first || p + 2u >= s->bc || (d[p] == 0 && d[p + 1] == 0)) break;
            s->gfx[s->ngfx].transition = d[p];
            s->gfx[s->ngfx].type = d[p + 1];
            s->gfx[s->ngfx].name = (sh_u16)(p + 2);
            s->ngfx++;
        }
    }

    /* choice records: read on from the first one up to the bytecode */
    p = 0;
    for (i = ptr[0]; i + 1u < ptr[1]; i += 2) {
        a = w16(d, i);
        if (a >= first && a < s->bc) { p = a; break; }
    }
    while (p && p + 6u <= s->bc && s->nchoices < SH_MAX_CHOICES) {
        sh_choice *c = &s->choice[s->nchoices];
        sh_u16 vb = w16(d, p), sj = w16(d, p + 2);
        int vi;
        c->var = (sh_u8)w16(d, p + 4);
        c->ntargets = 0;
        p += 6;
        while (p + 2u <= s->bc) {
            a = w16(d, p);
            if (a >= s->bc && a < len) {
                if (c->ntargets < SH_MAX_TARGETS) c->target[c->ntargets++] = a;
                p += 2;
                continue;
            }
            if (a == 0) p += 2;
            break;
        }
        vi = (vb >= first && vb < s->bc) ? find_verb(s, vb) : -1;
        c->verb = (sh_u8)(vi < 0 ? 0xFF : vi);
        c->subj = 0xFF;
        if (vi >= 0 && sj >= first && sj < s->bc) {
            for (k = 0; k < s->nsubj[vi]; k++)
                if (s->subj[vi][k] == sj) { c->subj = (sh_u8)k; break; }
            if (c->subj == 0xFF) {              /* compare by text */
                for (k = 0; k < s->nsubj[vi]; k++) {
                    const sh_u8 *x = d + s->subj[vi][k] + 1, *y = d + sj + 1;
                    while (*x && *x == *y) { x++; y++; }
                    if (*x == *y) { c->subj = (sh_u8)k; break; }
                }
            }
        }
        if (!c->ntargets) break;
        s->nchoices++;
    }
    return SH_OK;
}
