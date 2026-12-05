/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: an OVL script's header.
 *
 * An OVL file starts with a table of word offsets to its header sections:
 *   [0] the choice records    [1] the bytecode's start (also the header data's end)
 *   [2] the option lists      [3] (v2) the picture list
 * The first word tells the version: 0x0A = v3 (Season of the Sakura), 0x0C = v2 (The Three
 * Sisters' Story, Runaway City).  A few Sakura scripts have no header and are bytecode
 * from their first byte.
 *
 * Option lists: each verb with its subjects, as offsets of an ID byte + string.
 * Choice records: verb string, subject string (or none), the local variable counting how
 * often the choice was taken, and the code offsets to run the first, second... time. */
#ifndef SH_SCRIPT_H
#define SH_SCRIPT_H

#include "sh_types.h"

#define SH_MAX_VERBS    16
#define SH_MAX_SUBJ     16
#define SH_MAX_CHOICES  48
#define SH_MAX_TARGETS  32
#define SH_MAX_GFX      24
#define SH_NAME_LEN     13      /* 8.3 + NUL */

typedef struct {
    sh_u8  verb, subj;          /* indexes into the option lists; subj 0xFF = the verb alone */
    sh_u8  var;                 /* local variable: how many times taken -> which target */
    sh_u8  ntargets;
    sh_u16 target[SH_MAX_TARGETS];
} sh_choice;

typedef struct {
    sh_u8  transition, type;    /* type: 0x50 background (black first), 0x4E background, 0x38 sprite */
    sh_u16 name;                /* offset of the file name */
} sh_gfxdef;

typedef struct {
    const sh_u8 *d;
    sh_u32 len;
    sh_u8  ver;                 /* 2 or 3 */
    sh_u16 bc;                  /* where the bytecode starts */
    sh_u8  nverbs;
    sh_u16 verb[SH_MAX_VERBS];             /* offsets of ID byte + string */
    sh_u8  nsubj[SH_MAX_VERBS];
    sh_u16 subj[SH_MAX_VERBS][SH_MAX_SUBJ];
    sh_u8  nchoices;
    sh_choice choice[SH_MAX_CHOICES];
    sh_u8  ngfx;
    sh_gfxdef gfx[SH_MAX_GFX];
} sh_script;

/* Parse the header of `d` (len bytes, kept by the caller).  ver_hint (2 or 3) is used for
 * header-less scripts.  Returns SH_OK or SH_ERR_DATA. */
int sh_script_load(sh_script *s, const sh_u8 *d, sh_u32 len, int ver_hint);

/* The text of an option or picture name at offset `ofs` (verb/subject offsets point at the
 * ID byte; this skips it). */
const char *sh_script_str(const sh_script *s, sh_u16 ofs);

#endif
