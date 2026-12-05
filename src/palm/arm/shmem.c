/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the ARM block's arena (see shmem.h).  Every block starts with
 * an 8-byte header: its whole size (header included, a multiple of 8) and whether it is used;
 * blocks follow each other to the end of the arena. */
#include "shmem.h"

struct shm_block {
    sh_u32 size;
    sh_u32 used;
};

#define HDR ((sh_u32)sizeof(shm_block))

static shm_block *next_of(const shm_arena *a, shm_block *b)
{
    shm_block *n = (shm_block *)((sh_u8 *)b + b->size);
    return (sh_u8 *)n < (sh_u8 *)a->first + a->size ? n : 0;
}

void shm_init(shm_arena *a, void *mem, sh_u32 size)
{
    sh_u8 *p = (sh_u8 *)(((sh_u32)mem + 7) & ~7ul);
    size -= (sh_u32)(p - (sh_u8 *)mem);
    size &= ~7ul;
    a->first = (shm_block *)p;
    a->size = size;
    a->used = a->peak = 0;
    a->first->size = size;
    a->first->used = 0;
}

void *shm_alloc(shm_arena *a, sh_u32 n)
{
    shm_block *b;
    sh_u32 need = (n + HDR + 7) & ~7ul;
    if (!n || need < n) return 0;
    for (b = a->first; b; b = next_of(a, b)) {
        shm_block *nb;
        if (b->used) continue;
        while ((nb = next_of(a, b)) != 0 && !nb->used) b->size += nb->size;   /* join free ones */
        if (b->size < need) continue;
        if (b->size - need >= HDR + 16) {              /* split off the rest */
            nb = (shm_block *)((sh_u8 *)b + need);
            nb->size = b->size - need;
            nb->used = 0;
            b->size = need;
        }
        b->used = 1;
        a->used += b->size;
        if (a->used > a->peak) a->peak = a->used;
        return (sh_u8 *)b + HDR;
    }
    return 0;
}

void *shm_calloc(shm_arena *a, sh_u32 n)
{
    sh_u32 *p = (sh_u32 *)shm_alloc(a, n), i;
    if (p) for (i = 0; i < (n + 3) / 4; i++) p[i] = 0;
    return p;
}

void shm_free(shm_arena *a, void *p)
{
    shm_block *b, *nb;
    if (!p) return;
    b = (shm_block *)((sh_u8 *)p - HDR);
    if (!b->used) return;
    b->used = 0;
    a->used -= b->size;
    while ((nb = next_of(a, b)) != 0 && !nb->used) b->size += nb->size;
}

sh_u32 shm_largest(const shm_arena *a)
{
    shm_block *b;
    sh_u32 best = 0, run = 0;
    for (b = a->first; b; b = next_of(a, b)) {
        if (b->used) { run = 0; continue; }
        run += b->size;
        if (run > best) best = run;
    }
    return best > HDR ? best - HDR : 0;
}
