/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: Season of the Sakura's falling petals.  See sh_petals.h and doc/petals.md. */
#include "sh_petals.h"

/* Borland C++ rand(): 0..32767 */
static sh_s32 brand(sh_petals *ps)
{
    *ps->rnd = *ps->rnd * 22695477ul + 1ul;
    return (sh_s32)((*ps->rnd >> 16) & 0x7FFF);
}

/* rand() * n / 32768 in 32-bit signed arithmetic, truncating towards zero as Borland's
 * long division does (so a negative n gives 0..n+1). */
static sh_s16 r(sh_petals *ps, sh_s32 n)
{
    return (sh_s16)((brand(ps) * n) / 32768L);
}

static sh_u8 new_frame(sh_petals *ps)
{
    sh_u8 f = (sh_u8)r(ps, 16);
    f = (sh_u8)(f + (r(ps, 10) == 0 ? 16 : 0));
    return f;
}

void sh_petals_init(sh_petals *ps, int limit, sh_u32 *rnd)
{
    int i;
    ps->limit = (sh_s16)limit;
    ps->rnd = rnd;
    for (i = 0; i < SH_PETALS; i++) {
        sh_petal *p = &ps->p[i];
        p->vx = (sh_s16)(r(ps, 10) + 5);
        p->vy = (sh_s16)(r(ps, 3) + 4);
        p->x = (sh_s16)(r(ps, 400) + 50);
        p->y = r(ps, 450 - p->x);
        p->f = new_frame(ps);
    }
}

void sh_petals_step(sh_petals *ps)
{
    int i;
    for (i = 0; i < SH_PETALS; i++) {
        sh_petal *p = &ps->p[i];
        sh_s16 c, a, b;
        if (r(ps, p->vx) == 0) p->vx = (sh_s16)-p->vx;
        p->x = (sh_s16)(p->x + p->vx + r(ps, 5));
        p->y = (sh_s16)(p->y + p->vy);
        c = (sh_s16)(r(ps, p->vy) == 0);
        p->f = (sh_u8)(p->f + c * (r(ps, 3) - 1));
        p->f = (sh_u8)(p->f + (r(ps, p->vx) == 0 ? 16 : 0));
        if (p->x > 624) p->x = (sh_s16)(p->x - 616);
        if (p->x < 8) p->x = (sh_s16)(p->x + 640);
        a = r(ps, 2);
        b = r(ps, 2);
        p->f = (sh_u8)(p->f + ((a * b) << 3));
        if (p->y > ps->limit - 16) {
            p->vx = (sh_s16)(r(ps, 13) + 4);
            p->vy = (sh_s16)(r(ps, 6) + 4);
            {
                sh_s16 t = r(ps, 640 - p->x);
                p->y = (sh_s16)(t / 2);        /* (cdq; sub ax,dx; sar 1: halves towards zero) */
            }
            p->f = new_frame(ps);
        }
    }
}

int sh_petals_frame(const sh_petal *p)
{
    return (p->f & 0x10) ? (p->f & 0x13) : (p->f & 0x0F);
}
