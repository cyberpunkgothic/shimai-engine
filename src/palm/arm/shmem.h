/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: memory for the ARM block, from the one arena the app hands over
 * (the block never calls the OS).  First fit, blocks 8-byte aligned, free neighbours joined. */
#ifndef SHMEM_H
#define SHMEM_H

#include "sh_types.h"

typedef struct shm_block shm_block;
typedef struct {
    shm_block *first;
    sh_u32 size, used, peak;
} shm_arena;

void   shm_init(shm_arena *a, void *mem, sh_u32 size);
void  *shm_alloc(shm_arena *a, sh_u32 n);          /* 0 when there is no room */
void  *shm_calloc(shm_arena *a, sh_u32 n);         /* the same, cleared */
void   shm_free(shm_arena *a, void *p);             /* 0 is allowed */
sh_u32 shm_largest(const shm_arena *a);            /* the largest free block's room */

#endif
