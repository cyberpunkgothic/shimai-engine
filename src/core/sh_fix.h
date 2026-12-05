/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: typing slips in the games' text put right (doc/quirks.md Q27), in two ways:
 *   - sh_script_fix: as a script loads, a run of bytes replaced by one of the same length, so
 *     nothing in the script moves (for a slip that spans a command, such as a line break);
 *     a script without that exact run, once, is left alone.
 *   - sh_text_fix: as the VM reads a run of text, a word replaced by one of any length (the
 *     script itself, and so saves and jumps, are untouched); vm->fix_text turns it on.
 * Both are keyed by the script's name, so a slip only one release has is put right in that
 * one.  The hosts use neither with orig_bugs (SH_ORIGINAL_BUGS). */
#ifndef SH_FIX_H
#define SH_FIX_H

#include "sh_types.h"

#define SH_FIX_MAX 192      /* the longest run of text sh_text_fix gives back */

/* Patch script NAME ("SK_529.OVL") at D, LEN bytes.  Returns how many patches were made. */
int sh_script_fix(const char *name, sh_u8 *d, sh_u32 len);

/* The run of text SRC (LEN bytes, no command bytes, names not put in, LEN < SH_FIX_MAX / 2)
 * of script NAME, with its slips put right, into OUT (SH_FIX_MAX bytes).  Returns its new
 * length, or -1 when nothing in it needed putting right. */
int sh_text_fix(const char *name, const sh_u8 *src, sh_u32 len, sh_u8 *out);

#endif
