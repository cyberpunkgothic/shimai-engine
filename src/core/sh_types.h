/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: basic types shared by the core and every platform layer.
 *
 * The core is plain C99 and has to build for three very different targets:
 *   - desktop (MSVC, GCC, Clang; 32-bit int),
 *   - Palm OS 5 (Dmitry's m68k GCC with -mshort: int is 16 bits, no writable globals,
 *     no tables of pointers in read-only data),
 *   - Amiga (vbcc, 68000).
 * So: explicit widths everywhere a value can pass 32767, no global variables, no static
 * tables of pointers, and no platform headers in src/core. */
#ifndef SH_TYPES_H
#define SH_TYPES_H

typedef unsigned char  sh_u8;
typedef signed char    sh_s8;
typedef unsigned short sh_u16;
typedef signed short   sh_s16;
typedef unsigned long  sh_u32;   /* long is 32 bits on every target we build for */
typedef signed long    sh_s32;

#define SH_OK        0
#define SH_ERR_DATA  (-1)   /* the file isn't what we expected */
#define SH_ERR_SPACE (-2)   /* a buffer is too small */
#define SH_ERR_SHORT (-3)   /* the data ran out first: what was there is used (a damaged file) */

#endif
