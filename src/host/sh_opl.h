/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the YM3812 (OPL2), emulated by ymfm (Aaron Giles, BSD-3-Clause), behind a C
 * interface.  Mono, 16-bit, at the chip's own rate (SH_OPL_RATE, 49716 Hz). */
#ifndef SH_OPL_H
#define SH_OPL_H

#include "sh_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sh_opl sh_opl;

sh_opl *sh_opl_new(void);
void    sh_opl_free(sh_opl *o);
void    sh_opl_reset(sh_opl *o);
void    sh_opl_write(sh_opl *o, sh_u8 reg, sh_u8 val);
void    sh_opl_render(sh_opl *o, sh_s16 *out, sh_u32 n);
/* the same, in sh_pmd's chip_render form (ctx is the sh_opl) */
void    sh_opl_render_cb(void *ctx, sh_s16 *out, sh_u32 n);

#ifdef __cplusplus
}
#endif

#endif
